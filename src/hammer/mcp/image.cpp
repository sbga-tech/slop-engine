#include "mcp/prelude.h"

#undef min
#undef max
#include "mcp/image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "stb/stb_image_write.h"

namespace util
{
namespace
{
void append(void *ctx, void *data, int size)
{
	auto out = static_cast<std::vector<uint8_t> *>(ctx);
	auto p = static_cast<const uint8_t *>(data);
	out->insert(out->end(), p, p + size);
}
} // namespace

std::vector<uint8_t> encode_png(const uint8_t *pixels, int width, int height, int channels, int stride)
{
	std::vector<uint8_t> out;
	stbi_write_png_to_func(append, &out, width, height, channels, pixels, stride);
	return out;
}

std::vector<uint8_t> encode_jpeg(const uint8_t *pixels, int width, int height, int channels, int stride, int quality)
{
	std::vector<uint8_t> packed;
	const uint8_t *src = pixels;
	if (stride != width * channels)
	{
		packed.resize((size_t)width * height * channels);
		for (int y = 0; y < height; ++y)
			std::memcpy(&packed[(size_t)y * width * channels], pixels + (size_t)y * stride, (size_t)width * channels);
		src = packed.data();
	}
	std::vector<uint8_t> out;
	stbi_write_jpg_to_func(append, &out, width, height, channels, src, quality);
	return out;
}

std::string base64(const uint8_t *data, size_t size)
{
	static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve((size + 2) / 3 * 4);
	size_t i = 0;
	for (; i + 2 < size; i += 3)
	{
		uint32_t v = (data[i] << 16) | (data[i + 1] << 8) | data[i + 2];
		out += tbl[(v >> 18) & 63];
		out += tbl[(v >> 12) & 63];
		out += tbl[(v >> 6) & 63];
		out += tbl[v & 63];
	}
	if (i + 1 == size)
	{
		uint32_t v = data[i] << 16;
		out += tbl[(v >> 18) & 63];
		out += tbl[(v >> 12) & 63];
		out += "==";
	}
	else if (i + 2 == size)
	{
		uint32_t v = (data[i] << 16) | (data[i + 1] << 8);
		out += tbl[(v >> 18) & 63];
		out += tbl[(v >> 12) & 63];
		out += tbl[(v >> 6) & 63];
		out += '=';
	}
	return out;
}
} // namespace util
