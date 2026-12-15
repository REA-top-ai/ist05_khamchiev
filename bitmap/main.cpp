#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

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

std::uint16_t read_u16(const std::vector<unsigned char>& bytes, std::size_t offset) {
    if (offset + 2 > bytes.size()) {
        throw std::runtime_error("BMP header is truncated.");
    }
    return static_cast<std::uint16_t>(bytes[offset]) |
           (static_cast<std::uint16_t>(bytes[offset + 1]) << 8);
}

std::uint32_t read_u32(const std::vector<unsigned char>& bytes, std::size_t offset) {
    if (offset + 4 > bytes.size()) {
        throw std::runtime_error("BMP header is truncated.");
    }
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8) |
           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16) |
           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

std::int32_t read_i32(const std::vector<unsigned char>& bytes, std::size_t offset) {
    return static_cast<std::int32_t>(read_u32(bytes, offset));
}

struct Color {
    unsigned red;
    unsigned green;
    unsigned blue;
};

unsigned channel_value(unsigned pixel, unsigned mask) {
    const auto shift = std::countr_zero(mask);
    const unsigned width = std::bit_width(mask >> shift);
    const unsigned value = (pixel & mask) >> shift;
    // Repeat the source bits to fill an 8-bit channel, as in RGB565 decoding.
    unsigned expanded = value;
    unsigned bits = width;
    while (bits < 8) {
        expanded = (expanded << width) | value;
        bits += width;
    }
    return expanded >> (bits - 8);
}

bool valid_channel_mask(unsigned mask) {
    if (mask == 0 || mask > 0xffff) return false;
    const unsigned normalized = mask >> std::countr_zero(mask);
    return (normalized & (normalized + 1)) == 0;
}

void print_color(const char* label, const Pixel& color) {
    std::cout << label << " R: " << color.R
              << " G: " << color.G
              << " B: " << color.B << '\n';
}

void print_stats(char channel, const ChannelStats& stats, bool show_bins) {
    std::cout << channel << " mean: " << stats.mean() << "  median: " << stats.median() << '\n';
    if (show_bins) {
        std::cout << channel << " histogram [0..255]:";
        for (auto count : stats.histogram) std::cout << ' ' << count;
        std::cout << '\n';
    }
}

} // namespace

int main(int argc, char** argv) {
    const char* path = argc > 1 ? argv[1] : "image.bmp";

    try {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) {
            std::cerr << "Cannot open file: " << path << '\n';
            return 1;
        }

        const std::streamsize file_size = file.tellg();
        if (file_size < 54) {
            throw std::runtime_error("File is too small to contain a BMP header.");
        }

        std::vector<unsigned char> bytes(static_cast<std::size_t>(file_size));
        file.seekg(0, std::ios::beg);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), file_size)) {
            throw std::runtime_error("Could not read the entire file.");
        }

        if (bytes[0] != 'B' || bytes[1] != 'M') {
            throw std::runtime_error("The file does not have a BMP signature (BM).");
        }

        const std::uint32_t declared_file_size = read_u32(bytes, 2);
        const std::uint32_t pixel_offset_value = read_u32(bytes, 10);
        const std::uint32_t dib_header_size = read_u32(bytes, 14);
        if (dib_header_size < 40 || 14ULL + dib_header_size > bytes.size()) {
            throw std::runtime_error("Unsupported or truncated DIB header.");
        }

        const std::int32_t signed_width = read_i32(bytes, 18);
        const std::int32_t signed_height = read_i32(bytes, 22);
        const std::uint16_t planes = read_u16(bytes, 26);
        const std::uint16_t bits_per_pixel = read_u16(bytes, 28);
        const std::uint32_t compression = read_u32(bytes, 30);
        const std::uint32_t image_size = read_u32(bytes, 34);

        if (signed_width <= 0 || signed_height == 0 ||
            signed_height == std::numeric_limits<std::int32_t>::min()) {
            throw std::runtime_error("Invalid BMP dimensions.");
        }
        if (planes != 1) {
            throw std::runtime_error("Invalid BMP header: planes must be 1.");
        }
        const auto header_end = static_cast<std::size_t>(14ULL + dib_header_size);
        if (pixel_offset_value < header_end || pixel_offset_value > bytes.size()) {
            throw std::runtime_error("Invalid BMP pixel data offset.");
        }
        std::uint32_t palette_size = 0;
        Color masks{0x7c00, 0x03e0, 0x001f}; // Default 16-bit BI_RGB layout.
        if (bits_per_pixel == 16 && compression == 3) {
            // RGB masks follow the first 40 DIB bytes, also for extended headers.
            if ((dib_header_size != 40 && dib_header_size < 52) || pixel_offset_value < 66) {
                throw std::runtime_error("Missing BMP channel masks.");
            }
            masks = {read_u32(bytes, 54), read_u32(bytes, 58), read_u32(bytes, 62)};
            if (!valid_channel_mask(masks.red) || !valid_channel_mask(masks.green) ||
                !valid_channel_mask(masks.blue) || (masks.red & masks.green) ||
                (masks.red & masks.blue) || (masks.green & masks.blue)) {
                throw std::runtime_error("Invalid BMP channel masks.");
            }
        } else if (compression != 0 || (bits_per_pixel != 4 && bits_per_pixel != 16 &&
                                        bits_per_pixel != 24 && bits_per_pixel != 32)) {
            throw std::runtime_error("Unsupported BMP pixel format.");
        }
        if (bits_per_pixel == 4) {
            palette_size = read_u32(bytes, 46);
            if (palette_size == 0) palette_size = 16;
            if (palette_size > 16 || palette_size > (pixel_offset_value - header_end) / 4) {
                throw std::runtime_error("Invalid BMP palette size.");
            }
        }

        const auto width = static_cast<std::uint32_t>(signed_width);
        const auto height = static_cast<std::uint32_t>(signed_height < 0 ? -signed_height : signed_height);
        const bool top_down = signed_height < 0;
        const std::uint64_t row_bits = static_cast<std::uint64_t>(width) * bits_per_pixel;
        const std::uint64_t row_stride_64 = ((row_bits + 31) / 32) * 4;
        const std::uint64_t pixel_data_end = static_cast<std::uint64_t>(pixel_offset_value) + row_stride_64 * height;
        if (row_stride_64 > std::numeric_limits<std::size_t>::max() ||
            pixel_offset_value > bytes.size() || pixel_data_end > bytes.size()) {
            throw std::runtime_error("BMP pixel data is truncated or has invalid dimensions.");
        }

        const auto pixel_offset = static_cast<std::size_t>(pixel_offset_value);
        const auto row_stride = static_cast<std::size_t>(row_stride_64);
        const auto pixel_at = [&](std::uint32_t x, std::uint32_t y) -> Pixel {
            const auto row = pixel_offset + (top_down ? y : height - 1 - y) * row_stride;
            std::size_t position;
            if (bits_per_pixel == 4) {
                const unsigned packed = bytes[row + x / 2];
                const unsigned index = x % 2 == 0 ? packed >> 4 : packed & 15;
                if (index >= palette_size) throw std::runtime_error("Invalid BMP palette index.");
                position = header_end + index * 4;
            } else {
                position = row + static_cast<std::size_t>(x) * (bits_per_pixel / 8);
                if (bits_per_pixel == 16) {
                    const unsigned pixel = read_u16(bytes, position);
                    return {channel_value(pixel, masks.red), channel_value(pixel, masks.green),
                            channel_value(pixel, masks.blue)};
                }
            }
            return {bytes[position + 2], bytes[position + 1], bytes[position]};
        };

        std::vector<Pixel> pixels;
        const auto count = static_cast<std::uint64_t>(width) * height;
        if (count > pixels.max_size()) throw std::runtime_error("Bitmap is too large.");
        pixels.reserve(static_cast<std::size_t>(count));
        for (unsigned y = 0; y < height; ++y) {
            for (unsigned x = 0; x < width; ++x) pixels.push_back(pixel_at(x, y));
        }
        const Bitmap bitmap(signed_width, static_cast<int>(height), std::move(pixels));

        std::cout << "BMP header\n"
                  << "Signature: BM\n"
                  << "File size: " << declared_file_size << " bytes\n"
                  << "Pixel data offset: " << pixel_offset_value << " bytes\n"
                  << "DIB header size: " << dib_header_size << " bytes\n"
                  << "Width: " << width << " pixels\n"
                  << "Height: " << height << " pixels\n"
                  << "Planes: " << planes << '\n'
                  << "Bits per pixel: " << bits_per_pixel << '\n'
                  << "Compression: " << compression << (compression == 3 ? " (BI_BITFIELDS)\n" : " (BI_RGB)\n")
                  << "Image data size: " << image_size << " bytes\n\n"
                  << "Corner colors\n";

        print_color("Top-left:", bitmap.GetPixel(0, 0));
        print_color("Top-right:", bitmap.GetPixel(width - 1, 0));
        print_color("Bottom-left:", bitmap.GetPixel(0, height - 1));
        print_color("Bottom-right:", bitmap.GetPixel(width - 1, height - 1));

        const bool show_bins = argc > 2 && std::string(argv[2]) == "--histograms";
        std::cout << std::fixed << std::setprecision(3) << "\nExposure\n";
        print_stats('Y', bitmap.exposure(), show_bins);
        const auto original = bitmap.rgb_statistics();
        const auto balance = bitmap.white_balance(original);
        std::cout << "\nOriginal RGB\n";
        for (unsigned i = 0; i < 3; ++i) print_stats("RGB"[i], original[i], show_bins);
        std::cout << "\nWhite balance gains (R G B):";
        for (double gain : balance.gains) std::cout << ' ' << gain;
        std::cout << "\nCorrected RGB\n";
        for (unsigned i = 0; i < 3; ++i) print_stats("RGB"[i], balance.corrected[i], show_bins);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
