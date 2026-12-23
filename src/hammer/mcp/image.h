#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace util
{
// Encodes 8-bit pixels (channels = 3 RGB or 4 RGBA, rows top-down, `stride` bytes per row) as PNG.
std::vector<uint8_t> encode_png(const uint8_t *pixels, int width, int height, int channels, int stride);
// Encodes as JPEG (quality 1..100); channels 3 or 4 (alpha dropped).
std::vector<uint8_t> encode_jpeg(const uint8_t *pixels, int width, int height, int channels, int stride, int quality);
std::string base64(const uint8_t *data, size_t size);
} // namespace util
