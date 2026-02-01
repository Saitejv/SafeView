#pragma once

#include <cstdint>
#include <vector>

namespace safeview::analysis {

enum class PixelFormat {
  kBGRA8,
  kRGBA8
};

struct DownsampledFrame {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> luma;
};

DownsampledFrame DownsampleLuma(const uint8_t* data,
                                uint32_t width,
                                uint32_t height,
                                uint32_t stride,
                                uint32_t out_width,
                                uint32_t out_height,
                                PixelFormat format = PixelFormat::kBGRA8);

}  // namespace safeview::analysis
