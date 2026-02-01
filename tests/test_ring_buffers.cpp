#include <cassert>

#include "safeview/buffer/audio_ring_buffer.h"
#include "safeview/buffer/video_ring_buffer.h"

int main() {
  safeview::buffer::VideoRingBuffer video_buffer(2, 100);
  safeview::buffer::VideoFrame frame{};
  frame.timestamp_ns = 10;
  frame.width = 1;
  frame.height = 1;
  video_buffer.push(frame);

  safeview::buffer::VideoFrame out_frame{};
  assert(!video_buffer.popReady(50, &out_frame));
  assert(video_buffer.popReady(200, &out_frame));
  assert(out_frame.timestamp_ns == 10);

  safeview::buffer::AudioRingBuffer audio_buffer(2, 100);
  safeview::buffer::AudioBuffer audio{};
  audio.timestamp_ns = 20;
  audio.sample_rate = 48000;
  audio.channels = 2;
  audio.interleaved = {0.1f, -0.1f};
  audio_buffer.push(audio);

  safeview::buffer::AudioBuffer out_audio{};
  assert(!audio_buffer.popReady(50, &out_audio));
  assert(audio_buffer.popReady(200, &out_audio));
  assert(out_audio.timestamp_ns == 20);
  assert(out_audio.interleaved.size() == 2);
  return 0;
}
