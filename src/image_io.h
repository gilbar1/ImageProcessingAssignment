#pragma once
#include <stb/stb_image.h>
#include <stb/stb_image_write.h>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>

// Image I/O uses the same stb libraries provided in the lecturer's repository.
// Only decoding, encoding and file handling happen here; filters run on the GPU.
using Byte = unsigned char;

struct Image {
    int width;
    int height;
    std::vector<Byte> rgba;
};

inline Image loadImage(const std::filesystem::path& path) {
    int width = 0, height = 0, originalChannels = 0;
    // Request four channels even when the PNG contains RGB or grayscale.
    std::unique_ptr<Byte, decltype(&stbi_image_free)> pixels(
        stbi_load(path.string().c_str(), &width, &height, &originalChannels, 4),
        stbi_image_free);
    if (!pixels) throw std::runtime_error("Cannot load image: " + path.string());
    return {width, height,
            std::vector<Byte>(pixels.get(), pixels.get() + size_t(width) * height * 4)};
}

inline void saveImage(const std::filesystem::path& path,
                      const std::vector<Byte>& pixels, int width, int height) {
    if (pixels.size() != size_t(width) * height)
        throw std::runtime_error("Wrong grayscale image size");
    // One channel, one byte per pixel, and 'width' bytes between rows.
    if (!stbi_write_png(path.string().c_str(), width, height, 1, pixels.data(), width))
        throw std::runtime_error("Cannot save image: " + path.string());
}

inline void saveText(const std::filesystem::path& path, const std::vector<Byte>& values) {
    std::ofstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open output: " + path.string());
    for (size_t i = 0; i < values.size(); ++i) {
        if (i != 0) file << ',';
        file << unsigned(values[i]); // Print a number, not a character.
    }
    file.close();
    if (!file) throw std::runtime_error("Cannot write output: " + path.string());
}

// The PNGs store display intensities. TXT files store level indices or bits.
inline std::vector<Byte> textLevels(const std::vector<Byte>& image, int step) {
    std::vector<Byte> levels(image.size());
    for (size_t i = 0; i < image.size(); ++i)
        levels[i] = Byte((int(image[i]) + step / 2) / step);
    return levels;
}

inline std::vector<Byte> displayLevels(const std::vector<Byte>& levels, int step) {
    std::vector<Byte> pixels(levels.size());
    for (size_t i = 0; i < levels.size(); ++i) pixels[i] = Byte(levels[i] * step);
    return pixels;
}
