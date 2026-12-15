#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

struct Pixel {
    unsigned R, G, B;
    double Y;

    Pixel(unsigned r, unsigned g, unsigned b)
        : R(r), G(g), B(b), Y((2126.0 * r + 7152.0 * g + 722.0 * b) / 10000.0) {}
};

struct ChannelStats {
    std::array<std::uint64_t, 256> histogram{};
    double sum = 0;
    std::uint64_t count = 0;

    void add(double value) {
        ++histogram[std::lround(value)];
        sum += value;
        ++count;
    }

    double mean() const { return sum / count; }

    double median() const {
        const auto level_at = [&](std::uint64_t rank) {
            std::uint64_t cumulative = 0;
            for (unsigned level = 0; level < histogram.size(); ++level) {
                cumulative += histogram[level];
                if (cumulative > rank) return level;
            }
            throw std::logic_error("Empty or inconsistent histogram.");
        };
        return (level_at((count - 1) / 2) + level_at(count / 2)) / 2.0;
    }
};

using RGBStats = std::array<ChannelStats, 3>;

struct WhiteBalance {
    std::array<double, 3> gains;
    RGBStats corrected;
};

class Bitmap {
    int width, height;
    std::vector<Pixel> pixels;

public:
    Bitmap(int w, int h, std::vector<Pixel> data)
        : width(w), height(h), pixels(std::move(data)) {
        if (w <= 0 || h <= 0 || static_cast<std::uint64_t>(w) * h != pixels.size())
            throw std::invalid_argument("Invalid bitmap dimensions.");
    }

    Pixel GetPixel(int x, int y) const {
        if (x < 0 || x >= width || y < 0 || y >= height)
            throw std::out_of_range("Pixel outside image.");
        return pixels[static_cast<std::size_t>(y) * width + x];
    }

    ChannelStats exposure() const {
        ChannelStats stats;
        for (const Pixel& p : pixels) stats.add(p.Y);
        return stats;
    }

    RGBStats rgb_statistics() const {
        RGBStats stats{};
        for (const Pixel& p : pixels) {
            stats[0].add(p.R);
            stats[1].add(p.G);
            stats[2].add(p.B);
        }
        return stats;
    }

    WhiteBalance white_balance(const RGBStats& original) const {
        WhiteBalance result{};
        const double target = std::max({original[0].mean(), original[1].mean(), original[2].mean()});
        for (unsigned i = 0; i < 3; ++i) {
            const double avg = original[i].mean();
            result.gains[i] = avg == 0 ? 1.0 : target / avg;
        }
        for (const Pixel& p : pixels) {
            const std::array channels{p.R, p.G, p.B};
            for (unsigned i = 0; i < 3; ++i) {
                const double corrected = std::clamp(channels[i] * result.gains[i], 0.0, 255.0);
                result.corrected[i].add(std::round(corrected));
            }
        }
        return result;
    }
};
