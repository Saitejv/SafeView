#include <cassert>
#include <cstdint>
#include <vector>

#include "safeview/analysis/frame_downsampler.h"

namespace {

uint8_t LumaFromRGB(uint8_t r, uint8_t g, uint8_t b) {
  const uint16_t y = static_cast<uint16_t>(54 * r + 183 * g + 19 * b + 128);
  return static_cast<uint8_t>(y >> 8);
}

void SetBGRA(std::vector<uint8_t>& buffer,
             uint32_t width,
             uint32_t x,
             uint32_t y,
             uint8_t r,
             uint8_t g,
             uint8_t b,
             uint8_t a = 255) {
  const size_t idx = (static_cast<size_t>(y) * width + x) * 4;
  buffer[idx + 0] = b;
  buffer[idx + 1] = g;
  buffer[idx + 2] = r;
  buffer[idx + 3] = a;
}

}  // namespace

int main() {
  const uint32_t width = 4;
  const uint32_t height = 4;
  std::vector<uint8_t> pixels(width * height * 4, 0);

  for (uint32_t y = 0; y < 2; ++y) {
    for (uint32_t x = 0; x < 2; ++x) {
      SetBGRA(pixels, width, x, y, 255, 0, 0);
    }
    for (uint32_t x = 2; x < 4; ++x) {
      SetBGRA(pixels, width, x, y, 0, 255, 0);
    }
  }

  for (uint32_t y = 2; y < 4; ++y) {
    for (uint32_t x = 0; x < 2; ++x) {
      SetBGRA(pixels, width, x, y, 0, 0, 255);
    }
    for (uint32_t x = 2; x < 4; ++x) {
      SetBGRA(pixels, width, x, y, 255, 255, 255);
    }
  }

  safeview::analysis::DownsampledFrame down = safeview::analysis::DownsampleLuma(
      pixels.data(), width, height, 0, 2, 2, safeview::analysis::PixelFormat::kBGRA8);

  assert(down.width == 2);
  assert(down.height == 2);
  assert(down.luma.size() == 4);

  assert(down.luma[0] == LumaFromRGB(255, 0, 0));
  assert(down.luma[1] == LumaFromRGB(0, 255, 0));
  assert(down.luma[2] == LumaFromRGB(0, 0, 255));
  assert(down.luma[3] == LumaFromRGB(255, 255, 255));

  std::vector<uint8_t> uniform(width * height * 4, 0);
  for (uint32_t y = 0; y < height; ++y) {
    for (uint32_t x = 0; x < width; ++x) {
      SetBGRA(uniform, width, x, y, 50, 100, 150);
    }
  }

  safeview::analysis::DownsampledFrame down_single = safeview::analysis::DownsampleLuma(
      uniform.data(), width, height, 0, 1, 1, safeview::analysis::PixelFormat::kBGRA8);

  assert(down_single.width == 1);
  assert(down_single.height == 1);
  assert(down_single.luma.size() == 1);
  assert(down_single.luma[0] == LumaFromRGB(50, 100, 150));

  return 0;
}
