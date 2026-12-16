// MIDI helpers: byte-stream parser, message decoding for display, note
// names. No hardware dependencies.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace pt {
namespace midi {

enum EventKind : uint8_t {
  EV_MESSAGE, // channel, system common or realtime message in bytes[0..len)
  EV_SYSEX,   // complete SysEx (contents not kept), sysexLength bytes
};

struct Event {
  EventKind kind;
  uint8_t len;      // EV_MESSAGE: 1..3
  uint8_t bytes[3]; // status, data1, data2
  uint32_t sysexLength;

  uint8_t status() const { return bytes[0]; }
  bool isRealtime() const { return kind == EV_MESSAGE && bytes[0] >= 0xF8; }
};

// Turns a raw MIDI byte stream (TRS UART, or the bytes of USB-MIDI packets)
// into complete events. Handles running status and realtime bytes in the
// middle of other messages.
class Parser {
public:
  // Returns true when `out` holds a complete event.
  bool feed(uint8_t byte, Event &out);
  void reset() { *this = Parser(); }

private:
  uint8_t status_ = 0; // running status (0 = none)
  uint8_t data_[2] = {0, 0};
  uint8_t have_ = 0, need_ = 0;
  bool inSysex_ = false;
  uint32_t sysexLength_ = 0;
};

// Number of data bytes that follow a status byte.
uint8_t dataBytes(uint8_t status);

// Number of MIDI bytes in a USB-MIDI event packet, from its first byte
// (cable number / code index number).
uint8_t usbPacketLength(uint8_t header);

// "90 3C 64" (into >= 9 bytes)
void formatHex(const Event &e, char *out, size_t size);
// "NoteOn   1 C-4 100", "CC      1   7=127", "SysEx 12 bytes", ...
// At most 19 characters.
void describe(const Event &e, char *out, size_t size);

// "C-4", "F#2" (into >= 6 bytes). 60 = C-4 = middle C.
void noteName(int note, char *out);
// Equal temperament, A-4 (69) = 440 Hz.
float noteHz(int note);

// Common messages
inline Event noteOn(uint8_t channel, uint8_t note, uint8_t velocity) {
  return {EV_MESSAGE, 3,
          {(uint8_t)(0x90 | ((channel - 1) & 0x0F)), note, velocity}, 0};
}
inline Event noteOff(uint8_t channel, uint8_t note) {
  return {EV_MESSAGE, 3, {(uint8_t)(0x80 | ((channel - 1) & 0x0F)), note, 0},
          0};
}

} // namespace midi
} // namespace pt
