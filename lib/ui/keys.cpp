#include "pt/keys.h"

namespace pt {

static const uint32_t kRepeatDelayMs = 350;
static const uint32_t kRepeatRateMs = 70;

void KeyReader::update(uint32_t now) {
  keys_.pressed = keys_.released = keys_.repeat = 0;
  if ((int32_t)(now - next_sample_) < 0) {
    return;
  }
  next_sample_ = now + 5;

  uint16_t sample = scanKeys();
  if (sample != last_sample_) {
    last_sample_ = sample; // still bouncing: wait for a second equal sample
    return;
  }
  stable_ = sample;

  // Keys swallowed by swallow() stay ignored until released.
  swallowed_ &= stable_;
  uint16_t now_held = stable_ & ~swallowed_;
  uint16_t prev_held = keys_.held;

  keys_.held = now_held;
  keys_.pressed = now_held & ~prev_held;
  keys_.released = prev_held & ~now_held;
  keys_.repeat = keys_.pressed;

  uint16_t arrows = now_held & KEY_ARROWS;
  if (keys_.pressed & KEY_ARROWS) {
    repeat_at_ = now + kRepeatDelayMs;
  } else if (arrows && (int32_t)(now - repeat_at_) >= 0) {
    keys_.repeat |= arrows;
    repeat_at_ = now + kRepeatRateMs;
  }
}

void KeyReader::swallow() {
  swallowed_ = stable_;
  keys_.held = 0;
  keys_.pressed = keys_.released = keys_.repeat = 0;
}

} // namespace pt
