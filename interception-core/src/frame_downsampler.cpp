#include "safeview/analysis/frame_downsampler.h"

#include <algorithm>

namespace safeview::analysis {

namespace {

inline uint8_t LumaFromBGRA(const uint8_t* pixel) {
  const uint8_t b = pixel[0];
  const uint8_t g = pixel[1];
  const uint8_t r = pixel[2];
  const uint16_t y = static_cast<uint16_t>(54 * r + 183 * g + 19 * b + 128);
  return static_cast<uint8_t>(y >> 8);
}

inline uint8_t LumaFromRGBA(const uint8_t* pixel) {
  const uint8_t r = pixel[0];
  const uint8_t g = pixel[1];
  const uint8_t b = pixel[2];
  const uint16_t y = static_cast<uint16_t>(54 * r + 183 * g + 19 * b + 128);
  return static_cast<uint8_t>(y >> 8);
}

}  // namespace

DownsampledFrame DownsampleLuma(const uint8_t* data,
                                uint32_t width,
                                uint32_t height,
                                uint32_t stride,
                                uint32_t out_width,
                                uint32_t out_height,
                                PixelFormat format) {
  DownsampledFrame output{};
  if (!data || width == 0 || height == 0 || out_width == 0 || out_height == 0) {
    return output;
  }

  output.width = out_width;
  output.height = out_height;
  output.luma.resize(static_cast<size_t>(out_width) * out_height);

  const uint32_t bytes_per_pixel = 4;
  const uint32_t row_stride = stride == 0 ? width * bytes_per_pixel : stride;

  for (uint32_t oy = 0; oy < out_height; ++oy) {
    const uint32_t y0 = (static_cast<uint64_t>(oy) * height) / out_height;
    const uint32_t y1 = std::max<uint32_t>(y0 + 1,
                                           (static_cast<uint64_t>(oy + 1) * height) / out_height);

    for (uint32_t ox = 0; ox < out_width; ++ox) {
      const uint32_t x0 = (static_cast<uint64_t>(ox) * width) / out_width;
      const uint32_t x1 = std::max<uint32_t>(x0 + 1,
                                             (static_cast<uint64_t>(ox + 1) * width) / out_width);

      uint64_t sum = 0;
      uint64_t count = 0;

      for (uint32_t y = y0; y < y1; ++y) {
        const uint8_t* row = data + static_cast<size_t>(y) * row_stride;
        for (uint32_t x = x0; x < x1; ++x) {
          const uint8_t* pixel = row + static_cast<size_t>(x) * bytes_per_pixel;
          const uint8_t luma = (format == PixelFormat::kRGBA8)
                                   ? LumaFromRGBA(pixel)
                                   : LumaFromBGRA(pixel);
          sum += luma;
          ++count;
        }
      }

      const uint8_t avg = count == 0 ? 0 : static_cast<uint8_t>(sum / count);
      output.luma[static_cast<size_t>(oy) * out_width + ox] = avg;
    }
  }

  return output;
}

}  // namespace safeview::analysis
