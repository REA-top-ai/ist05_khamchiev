#include "Bitmap.hpp"

#include <exception>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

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
        const Bitmap bitmap(path);
        const auto& header = bitmap.header();

        std::cout << "BMP header\n"
                  << "Signature: BM\n"
                  << "File size: " << header.file_size << " bytes\n"
                  << "Pixel data offset: " << header.pixel_offset << " bytes\n"
                  << "DIB header size: " << header.dib_size << " bytes\n"
                  << "Width: " << header.width << " pixels\n"
                  << "Height: " << header.height << " pixels\n"
                  << "Planes: " << header.planes << '\n'
                  << "Bits per pixel: " << header.bits_per_pixel << '\n'
                  << "Compression: " << header.compression << (header.compression == 3 ? " (BI_BITFIELDS)\n" : " (BI_RGB)\n")
                  << "Image data size: " << header.image_size << " bytes\n\n"
                  << "Corner colors\n";

        print_color("Top-left:", bitmap.GetPixel(0, 0));
        print_color("Top-right:", bitmap.GetPixel(header.width - 1, 0));
        print_color("Bottom-left:", bitmap.GetPixel(0, header.height - 1));
        print_color("Bottom-right:", bitmap.GetPixel(header.width - 1, header.height - 1));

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
