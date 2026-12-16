// Debounced key state with edge detection and auto-repeat.
#pragma once
#include "input.h" // KEY_LEFT ... KEY_START bit values
#include <stdint.h>

namespace pt {

static const uint16_t KEY_ARROWS = KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN;
static const uint16_t KEY_ALL = 0x1FF;

struct Keys {
  uint16_t held = 0;     // currently down
  uint16_t pressed = 0;  // went down this frame
  uint16_t released = 0; // went up this frame
  uint16_t repeat = 0;   // pressed, plus auto-repeat ticks for arrow keys

  bool down(uint16_t k) const { return (held & k) == k; }
  bool hit(uint16_t k) const { return pressed & k; }
  bool rep(uint16_t k) const { return repeat & k; }
};

class KeyReader {
public:
  // Call every main-loop pass. Samples the keys at most every 5 ms; a change
  // is accepted after two equal samples (5-10 ms debounce).
  void update(uint32_t now_ms);
  const Keys &keys() const { return keys_; }
  // Treat everything currently held as already handled (e.g. after a page
  // switch) so it doesn't trigger again before being released.
  void swallow();

private:
  Keys keys_;
  uint16_t last_sample_ = 0;
  uint16_t stable_ = 0;
  uint16_t swallowed_ = 0;
  uint32_t next_sample_ = 0;
  uint32_t repeat_at_ = 0;
};

} // namespace pt
