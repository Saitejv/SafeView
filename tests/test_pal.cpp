#include <cassert>

#include "safeview/pal/interfaces.h"

int main() {
  auto gpu = safeview::pal::CreateGPUContext();
  auto audio = safeview::pal::CreateAudioOutput();
  auto clock = safeview::pal::CreateHighResClock();

  assert(gpu != nullptr);
  assert(audio != nullptr);
  assert(clock != nullptr);

  assert(audio->sampleRate() > 0);
  assert(audio->channels() > 0);
  double now = clock->nowSeconds();
  assert(now > 0.0);
  return 0;
}
