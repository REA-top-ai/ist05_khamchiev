#pragma once

#include <array>
#include <cstdint>
#include <vector>

struct Pixel {
    unsigned R, G, B;
    double Y;

    Pixel(unsigned r, unsigned g, unsigned b);
};

struct ChannelStats {
    std::array<std::uint64_t, 256> histogram{};
    double sum = 0;
    std::uint64_t count = 0;

    void add(double value);
    double mean() const;
    double median() const;
};

using RGBStats = std::array<ChannelStats, 3>;

struct WhiteBalance {
    std::array<double, 3> gains;
    RGBStats corrected;
};

struct BitmapHeader {
    std::uint32_t file_size, pixel_offset, dib_size;
    int width, height;
    std::uint16_t planes, bits_per_pixel;
    std::uint32_t compression, image_size;
};

class Bitmap {
public:
    explicit Bitmap(const char* path);
    const BitmapHeader& header() const { return header_; }
    Pixel GetPixel(int x, int y) const;
    ChannelStats exposure() const;
    RGBStats rgb_statistics() const;
    WhiteBalance white_balance(const RGBStats& original) const;

private:
    BitmapHeader header_{};
    std::vector<Pixel> pixels;
};
