#include <cassert>

#include "safeview/sync/av_pipeline.h"

int main() {
  safeview::sync::AVPipeline pipeline(4, 4, 100);
  pipeline.setMaxDriftNs(10);

  safeview::buffer::VideoFrame video{};
  video.timestamp_ns = 100;
  video.width = 1;
  video.height = 1;

  safeview::buffer::AudioBuffer audio{};
  audio.timestamp_ns = 105;
  audio.sample_rate = 48000;
  audio.channels = 2;
  audio.interleaved = {0.0f, 0.0f};

  pipeline.pushVideo(video);
  pipeline.pushAudio(audio);

  safeview::buffer::VideoFrame out_video{};
  safeview::buffer::AudioBuffer out_audio{};

  auto output = pipeline.popReady(150, &out_video, &out_audio);
  assert(!output.has_video);
  assert(!output.has_audio);

  auto output_ready = pipeline.popReady(1000, &out_video, &out_audio);
  assert(output_ready.has_video);
  assert(output_ready.has_audio);

  safeview::buffer::VideoFrame video2{};
  video2.timestamp_ns = 200;
  safeview::buffer::AudioBuffer audio2{};
  audio2.timestamp_ns = 500;
  audio2.sample_rate = 48000;
  audio2.channels = 2;
  audio2.interleaved = {0.1f, -0.1f};

  pipeline.pushVideo(video2);
  pipeline.pushAudio(audio2);

  auto output_hold = pipeline.popReady(1000, &out_video, &out_audio);
  assert(output_hold.decision.should_hold_audio);
  assert(output_hold.has_video);
  assert(!output_hold.has_audio);

  return 0;
}
