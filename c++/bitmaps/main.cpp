#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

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

Color pixel_at(const std::vector<unsigned char>& bytes,
               std::size_t pixel_offset,
               std::size_t row_stride,
               std::uint32_t width,
               std::uint32_t height,
               bool top_down,
               std::uint16_t bits_per_pixel,
               std::uint32_t x,
               std::uint32_t y) {
    const std::uint32_t stored_y = top_down ? y : height - 1 - y;
    const std::size_t pixel_size = bits_per_pixel / 8;
    const std::size_t position = pixel_offset + stored_y * row_stride + x * pixel_size;
    return {bytes[position + 2], bytes[position + 1], bytes[position]};
}

void print_color(const char* label, const Color& color) {
    std::cout << label << " R: " << color.red
              << " G: " << color.green
              << " B: " << color.blue << '\n';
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
        if ((bits_per_pixel != 24 && bits_per_pixel != 32) || compression != 0) {
            throw std::runtime_error("Only uncompressed 24-bit and 32-bit BMP files are supported.");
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

        std::cout << "BMP header\n"
                  << "Signature: BM\n"
                  << "File size: " << declared_file_size << " bytes\n"
                  << "Pixel data offset: " << pixel_offset_value << " bytes\n"
                  << "DIB header size: " << dib_header_size << " bytes\n"
                  << "Width: " << width << " pixels\n"
                  << "Height: " << height << " pixels\n"
                  << "Planes: " << planes << '\n'
                  << "Bits per pixel: " << bits_per_pixel << '\n'
                  << "Compression: " << compression << " (BI_RGB)\n"
                  << "Image data size: " << image_size << " bytes\n\n"
                  << "Corner colors\n";

        print_color("Top-left:", pixel_at(bytes, pixel_offset, row_stride, width, height,
                                          top_down, bits_per_pixel, 0, 0));
        print_color("Top-right:", pixel_at(bytes, pixel_offset, row_stride, width, height,
                                           top_down, bits_per_pixel, width - 1, 0));
        print_color("Bottom-left:", pixel_at(bytes, pixel_offset, row_stride, width, height,
                                             top_down, bits_per_pixel, 0, height - 1));
        print_color("Bottom-right:", pixel_at(bytes, pixel_offset, row_stride, width, height,
                                              top_down, bits_per_pixel, width - 1, height - 1));
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }

    return 0;
}
