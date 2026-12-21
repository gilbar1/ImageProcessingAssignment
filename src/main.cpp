#include "image_io.h"
#include "gl_image_processing.h"
#include <chrono>
#include <iostream>

#ifndef ASSIGNMENT1_SHADER_PATH
#define ASSIGNMENT1_SHADER_PATH "image_compute.glsl"
#endif

int main(int argc, char** argv) {
    try {
        if (argc > 3) throw std::runtime_error("Usage: assignment.exe [input.png [output-directory]]");
        const std::filesystem::path inputPath = argc > 1 ? argv[1] : "Lenna.png";
        const std::filesystem::path outputDir = argc > 2 ? argv[2] : ".";
        std::filesystem::create_directories(outputDir);
        const auto start = std::chrono::steady_clock::now();

        // 1. Read the PNG using the lecturer's stb library: four bytes per pixel.
        const Image input = loadImage(inputPath);
        GlImageProcessing gpu(input.width, input.height, ASSIGNMENT1_SHADER_PATH);
        std::cout << "GPU: " << glGetString(GL_RENDERER) << '\n';

        // 2. All filters execute on the GPU. The CPU only handles I/O and scales
        // level indices to display intensities (or the reverse for TXT files).
        const auto gray = gpu.grayscale(input.rgba);
        saveImage(outputDir / "Grayscale.png", gray, input.width, input.height);
        saveText(outputDir / "Grayscale.txt", textLevels(gray, 17));

        // 3. Each branch below starts with the SAME original grayscale array.
        const auto dots = gpu.halftone(gray);
        saveImage(outputDir / "Haftone.png", dots, input.width * 2, input.height * 2);
        saveText(outputDir / "Halftone.txt", textLevels(dots, 255));

        const auto levels = gpu.floydSteinberg(gray);
        saveImage(outputDir / "FloyedSteinberg.png", displayLevels(levels, 17), input.width, input.height);
        saveText(outputDir / "FloyedSteinberg.txt", levels);

        const auto bits = gpu.canny(gray);
        saveImage(outputDir / "Canny.png", displayLevels(bits, 255), input.width, input.height);
        saveText(outputDir / "Canny.txt", bits);

        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::cout << "Saved four PNGs and four TXT files from " << input.width << 'x' << input.height
                  << " to " << outputDir.string() << " (" << seconds << " seconds including setup and I/O)\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
