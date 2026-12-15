#include "render.hpp"
#include <filesystem>
#include <new>
#include <fftw3.h>

#include <cmath>
#include <complex>
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

using Image = std::vector<double>; // grayscale, row-major, N x N, values in [0,1]
using Spectrum = std::vector<std::complex<double>>; // r2c layout: N x (N/2 + 1)

// ---------------------------------------------------------------------------
static Image renderGray(const rt::Scene& scene, int N, double tile) {

    auto rgb = rt::render(scene,rt::freeScreen(scene),N,N,tile); // exactly N*N primary rays (one per pixel center)
    Image img(size_t(N) * N);
    for (size_t k = 0; k < img.size(); ++k)
        img[k] = (0.299 * rgb[3 * k] + 0.587 * rgb[3 * k + 1] + 0.114 * rgb[3 * k + 2]) / 255.0;
    return img;
}

static Spectrum fft2(const Image& img, int N) {
    int W = N / 2 + 1;
    std::vector<double> in(img);
    fftw_complex* out = fftw_alloc_complex(size_t(N) * W);
    if (!out) throw std::bad_alloc();
    fftw_plan plan = fftw_plan_dft_r2c_2d(N, N, in.data(), out, FFTW_ESTIMATE);
    if (!plan) { fftw_free(out); throw std::runtime_error("FFTW plan creation failed"); }
    fftw_execute(plan);
    Spectrum s(size_t(N) * W);
    for (size_t k = 0; k < s.size(); ++k) s[k] = {out[k][0], out[k][1]};
    fftw_destroy_plan(plan);
    fftw_free(out);
    return s;
}

static Image ifft2(const Spectrum& s, int N) {
    int W = N / 2 + 1;
    fftw_complex* in = fftw_alloc_complex(size_t(N) * W);
    if (!in) throw std::bad_alloc();
    for (size_t k = 0; k < s.size(); ++k) { in[k][0] = s[k].real(); in[k][1] = s[k].imag(); }
    Image out(size_t(N) * N);
    fftw_plan plan = fftw_plan_dft_c2r_2d(N, N, in, out.data(), FFTW_ESTIMATE);
    if (!plan) { fftw_free(in); throw std::runtime_error("FFTW plan creation failed"); }
    fftw_execute(plan);
    fftw_destroy_plan(plan);
    fftw_free(in);
    for (double& v : out) v /= double(N) * N; // FFTW is unnormalized
    return out;
}

// Signed frequency (cycles per image) of row index ky.
static int signedFreq(int k, int N) { return k <= N / 2 ? k : k - N; }

// Magnitude of the full (Hermitian-symmetric) spectrum at (ky, kx), both signed.
static double magAt(const Spectrum& s, int N, int ky, int kx) {
    int W = N / 2 + 1;
    if (kx < 0) { kx = -kx; ky = -ky; } // F(-u,-v) = conj(F(u,v))
    int row = ((ky % N) + N) % N;
    return std::abs(s[size_t(row) * W + kx]);
}

// Highest frequency (max over both axes, in cycles per image) whose magnitude is at least
// `threshold` times the strongest non-DC component.
static int findMaxFrequency(const Spectrum& s, int N, double threshold) {
    int W = N / 2 + 1;
    double peak = 0;
    for (int r = 0; r < N; ++r)
        for (int c = 0; c < W; ++c)
            if (r || c) peak = std::max(peak, std::abs(s[size_t(r) * W + c]));
    int fmax = 0;
    for (int r = 0; r < N; ++r)
        for (int c = 0; c < W; ++c) {
            if (!r && !c) continue;
            if (std::abs(s[size_t(r) * W + c]) >= threshold * peak)
                fmax = std::max(fmax, std::max(std::abs(signedFreq(r, N)), c));
        }
    return fmax;
}

// Ideal low-pass reconstruction: zero-pad the low-res spectrum up to size M and invert.
// Rays go through pixel *centers*, so low-res sample k lies at (k + 0.5) * M/n - 0.5 in
// dense-pixel coordinates; that sub-pixel offset is applied as a phase shift.
static Image reconstruct(const Spectrum& low, int n, int M) {
    const double PI = 3.14159265358979323846;
    int wl = n / 2 + 1, wm = M / 2 + 1;
    double delta = 0.5 * double(M) / n - 0.5; // offset in dense pixels (same for x and y)
    Spectrum big(size_t(M) * wm, {0, 0});
    for (int r = 0; r < n; ++r) {
        int fy = signedFreq(r, n);
        if (std::abs(fy) * 2 == n) continue; // drop the ambiguous Nyquist row
        int rm = ((fy % M) + M) % M;
        for (int c = 0; c < wl; ++c) {
            if (c * 2 == n) continue;        // drop the ambiguous Nyquist column
            double phase = -2.0 * PI * (c + fy) * delta / M;
            big[size_t(rm) * wm + c] = low[size_t(r) * wl + c] * std::polar(1.0, phase);
        }
    }
    Image img = ifft2(big, M);
    double scale = double(M) * M / (double(n) * n); // undo the different normalization
    for (double& v : img) v *= scale;
    return img;
}

// Keep only frequencies |f| < fc (box in frequency space) - the band-limited "truth".
static Image lowPass(const Spectrum& s, int N, int fc) {
    int W = N / 2 + 1;
    Spectrum f = s;
    for (int r = 0; r < N; ++r)
        for (int c = 0; c < W; ++c)
            if (std::abs(signedFreq(r, N)) >= fc || c >= fc) f[size_t(r) * W + c] = 0;
    return ifft2(f, N);
}

static double rmse(const Image& a, const Image& b) {
    double sum = 0;
    for (size_t k = 0; k < a.size(); ++k) sum += (a[k] - b[k]) * (a[k] - b[k]);
    return std::sqrt(sum / a.size());
}

// ---------------------------------------------------------------------------
static void saveGray(const std::string& path, const Image& img, int N) {
    std::vector<unsigned char> px(img.size());
    for (size_t k = 0; k < img.size(); ++k)
        px[k] = (unsigned char)std::lround(std::clamp(img[k], 0.0, 1.0) * 255);
    if (!stbi_write_png(path.c_str(), N, N, 1, px.data(), N)) throw std::runtime_error(path);
}

// Centered log-magnitude spectrum, shown on a fixed window of +-`window` cycles/image so
// spectra of different resolutions are directly comparable. Out-of-band area is dark blue.
static void saveSpectrum(const std::string& path, const Spectrum& s, int N, int window) {
    const int S = 512;
    std::vector<double> logMag(size_t(S) * S, -1);
    double mx = 0;
    for (int y = 0; y < S; ++y)
        for (int x = 0; x < S; ++x) {
            int ky = int(std::floor((0.5 - (y + 0.5) / S) * 2 * window + 0.5));
            int kx = int(std::floor(((x + 0.5) / S - 0.5) * 2 * window + 0.5));
            if (std::abs(ky) > N / 2 || std::abs(kx) > N / 2) continue; // beyond this image's band
            double v = std::log1p(magAt(s, N, ky, kx));
            logMag[size_t(y) * S + x] = v;
            mx = std::max(mx, v);
        }
    std::vector<unsigned char> px(size_t(S) * S * 3);
    for (size_t k = 0; k < logMag.size(); ++k) {
        if (logMag[k] < 0) { px[3 * k] = 10; px[3 * k + 1] = 20; px[3 * k + 2] = 60; continue; }
        unsigned char g = (unsigned char)std::lround(255 * logMag[k] / mx);
        px[3 * k] = px[3 * k + 1] = px[3 * k + 2] = g;
    }
    rt::save(path,px,S,S);
}

// ---------------------------------------------------------------------------
int main(int argc, char** argv) try {
    if (argc < 2 || argc > 5)
        throw std::runtime_error("Usage: sampling scene.txt [output-dir] [tile-size] [threshold]");
    const std::string outDir = argc>2 ? argv[2] : "bonus/output";
    const double checkerScale = argc>3 ? std::stod(argv[3]) : 0.25;
    const double threshold = argc>4 ? std::stod(argv[4]) : 0.1;
    constexpr int denseN=1024;
    if (!(checkerScale>=0.01 && checkerScale<=0.5 && threshold>0 && threshold<=1))
        throw std::runtime_error("Expected tile size in [0.01,0.5] and threshold in (0,1]");
    auto scene=rt::readScene(argv[1]);
    std::filesystem::create_directories(outDir);

    std::printf("Checkerboard square size (scaleParameter): %.3f\n", checkerScale);

    // 1-2. Dense rendering + FFT
    Image dense = renderGray(scene, denseN, checkerScale);
    Spectrum denseF = fft2(dense, denseN);
    saveGray(outDir + "/1_dense.png", dense, denseN);

    // 3. Max significant frequency -> Nyquist rate
    int fmax = findMaxFrequency(denseF, denseN, threshold);
    // Fundamental of the checkerboard = strongest non-DC peak
    int f0 = findMaxFrequency(denseF, denseN, 0.999);
    int nyquistN = 2 * fmax + 2;    // strictly more than 2 samples per period of f_max
    if (nyquistN > denseN || f0 < 2) throw std::runtime_error("Unresolved band: adjust threshold or tile size");
    int underN = std::max(2, (3 * f0) / 2); // below 2*f0: even the fundamental aliases
    if (underN % 2) --underN;

    std::printf("Dense render: %d x %d = %d rays\n", denseN, denseN, denseN * denseN);
    std::printf("Fundamental frequency f0      : %d cycles/image\n", f0);
    std::printf("Max significant frequency     : %d cycles/image (threshold %.0f%% of peak)\n",
                fmax, threshold * 100);
    std::printf("Nyquist sampling rate (>2fmax): %d samples/image side -> %d rays\n",
                nyquistN, nyquistN * nyquistN);
    std::printf("Under-sampled rate (<2f0)     : %d samples/image side -> %d rays\n",
                underN, underN * underN);

    // 4-5. Re-render at the derived sampling rates + FFT
    Image nyq = renderGray(scene, nyquistN, checkerScale);
    Spectrum nyqF = fft2(nyq, nyquistN);
    Image under = renderGray(scene, underN, checkerScale);
    Spectrum underF = fft2(under, underN);

    // 6. Compare: reconstruct both back to the dense grid and measure the error
    Image nyqRec = reconstruct(nyqF, nyquistN, denseN);
    Image underRec = reconstruct(underF, underN, denseN);
    Image bandLimited = lowPass(denseF, denseN, nyquistN / 2);
    Image bandLimitedUnder = lowPass(denseF, denseN, underN / 2);

    int window = int(nyquistN * 0.75); // show a bit beyond the Nyquist band
    saveSpectrum(outDir + "/2_dense_spectrum.png", denseF, denseN, window);
    saveGray(outDir + "/3_nyquist_samples.png", nyq, nyquistN);
    saveSpectrum(outDir + "/4_nyquist_spectrum.png", nyqF, nyquistN, window);
    saveGray(outDir + "/5_nyquist_reconstructed.png", nyqRec, denseN);
    saveGray(outDir + "/6_under_samples.png", under, underN);
    saveSpectrum(outDir + "/7_under_spectrum.png", underF, underN, window);
    saveGray(outDir + "/8_under_reconstructed.png", underRec, denseN);
    saveGray(outDir + "/9_dense_bandlimited.png", bandLimited, denseN);

    std::printf("\nRMSE vs dense render:\n");
    std::printf("  Nyquist-rate reconstruction      : %.4f\n", rmse(nyqRec, dense));
    std::printf("  under-sampled reconstruction     : %.4f\n", rmse(underRec, dense));
    std::printf("RMSE vs dense band-limited to the same band:\n");
    std::printf("  Nyquist-rate reconstruction      : %.4f\n", rmse(nyqRec, bandLimited));
    std::printf("  under-sampled reconstruction     : %.4f\n", rmse(underRec, bandLimitedUnder));
    // A checkerboard is a product of two square waves, so its strongest peaks lie on the
    // diagonals (+-f0, +-f0), not on the axes.
    std::printf("\nStrongest (fundamental) peak, magnitude normalized by #samples:\n");
    std::printf("  dense   at (%d,%d) : %.4f\n", f0, f0,
                magAt(denseF, denseN, f0, f0) / (double(denseN) * denseN));
    std::printf("  Resampled strongest axis bin: %d\n", findMaxFrequency(nyqF, nyquistN, 0.999));
    std::printf("  Nyquist at (%d,%d) : %.4f\n", f0, f0,
                magAt(nyqF, nyquistN, f0, f0) / (double(nyquistN) * nyquistN));
    int aliasF = findMaxFrequency(underF, underN, 0.999);
    std::printf("  under-sampled      : strongest peak at %d cycles/image (aliased; true f0 = %d)\n",
                aliasF, f0);

    // Error as a function of the sampling rate.
    std::printf("\nSampling-rate sweep (samples per side -> rays, RMSE of reconstruction vs dense):\n");
    std::vector<int> rates = {underN, 2 * f0, 4 * f0, nyquistN / 2, nyquistN, 2 * nyquistN, 4 * nyquistN};
    for (int n : rates) {
        if (n % 2) ++n;
        if (n >= denseN) continue;
        Spectrum f = fft2(renderGray(scene, n, checkerScale), n);
        std::printf("  %5d -> %8d rays : RMSE %.4f%s\n", n, n * n, rmse(reconstruct(f, n, denseN), dense),
                    n == nyquistN ? "   <- Nyquist rate" : (n < 2 * f0 ? "   (below 2*f0)" : ""));
    }

    return 0;
}
catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
