#include <cassert>

#include "safeview/sync/av_sync_controller.h"

int main() {
  safeview::sync::AVSyncController controller;
  controller.setMaxDriftNs(10);

  auto decision_ok = controller.evaluate(100, 105);
  assert(!decision_ok.should_hold_video);
  assert(!decision_ok.should_hold_audio);

  auto decision_audio_fast = controller.evaluate(100, 200);
  assert(decision_audio_fast.should_hold_audio);
  assert(!decision_audio_fast.should_hold_video);

  auto decision_video_fast = controller.evaluate(200, 100);
  assert(decision_video_fast.should_hold_video);
  assert(!decision_video_fast.should_hold_audio);
  return 0;
}
