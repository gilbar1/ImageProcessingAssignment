#include "render.hpp"
#include <fftw3.h>
#include <complex>
#include <iostream>

// Each FFT bin measures cycles across the fixed two-unit field of view.
struct Spectrum { int maxBin; double fundamental; };
Spectrum measure(const std::vector<unsigned char>& pixels,int n,const std::string& name) {
    std::vector<double> input(size_t(n)*n);
    for (size_t i=0;i<input.size();++i) input[i]=pixels[3*i]/255.0;
    int columns=n/2+1;
    std::vector<std::complex<double>> coefficients(size_t(n)*columns);
    auto plan=fftw_plan_dft_r2c_2d(n,n,input.data(),reinterpret_cast<fftw_complex*>(coefficients.data()),FFTW_ESTIMATE);
    if (!plan) throw std::runtime_error("Could not create FFTW plan");
    fftw_execute(plan);
    fftw_destroy_plan(plan);
    double peak=0;
    for(size_t k=1;k<coefficients.size();++k) peak=std::max(peak,std::abs(coefficients[k]));
    int maxBin=0;
    std::vector<unsigned char> spectrum(size_t(n)*n*3);
    for(int y=0;y<n;++y) for(int x=0;x<n;++x) {
        int row=x<columns ? y : (n-y)%n;
        int col=x<columns ? x : n-x;
        double magnitude=std::abs(coefficients[size_t(row)*columns+col]);
        // Exclude small coefficients introduced by rounding pixels to eight bits.
        if ((x||y) && magnitude>0.01*peak)
            maxBin=std::max({maxBin,std::min(x,n-x),std::min(y,n-y)});
        unsigned char gray=static_cast<unsigned char>(255*std::log1p(magnitude)/std::log1p(std::abs(coefficients[0])));
        size_t out=3*(size_t((y+n/2)%n)*n+(x+n/2)%n);
        std::fill_n(spectrum.begin()+out,3,gray);
    }
    rt::save(name,spectrum,n,n);
    return {maxBin,std::abs(coefficients[size_t(8)*columns+8])/(double(n)*n)};
}
int main(int argc,char** argv) {
    try {
        if(argc!=2) throw std::runtime_error("Usage: sampling scenes/checkerboard.txt");
        const auto scene=rt::readScene(argv[1]);
        auto run=[&](int size,const std::string& label) {
            auto pixels=rt::render(scene,rt::freeScreen(scene),size,size,0.125);
            rt::save(label+".png",pixels,size,size);
            return measure(pixels,size,label+"_fft.png");
        };
        constexpr int pilot=256;
        Spectrum before=run(pilot,"pilot");
        int samples=2*before.maxBin+1; // strictly above the measured Nyquist bound
        Spectrum after=run(samples,"resampled");
        std::cout<<"Pilot: "<<pilot<<" x "<<pilot<<", retained maximum axis frequency: "<<before.maxBin
                 <<" cycles/field\nResampled: "<<samples<<" x "<<samples<<", rays: "<<samples*samples
                 <<", retained maximum axis frequency: "<<after.maxBin
                 <<" cycles/field\nNormalized (8,8) amplitudes: "<<before.fundamental<<" and "<<after.fundamental<<"\n";
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
