#include "pt/midi.h"
#include <math.h>
#include <stdio.h>

namespace pt {
namespace midi {

uint8_t dataBytes(uint8_t st) {
  switch (st & 0xF0) {
  case 0xC0:
  case 0xD0:
    return 1;
  case 0xF0:
    return st == 0xF2 ? 2 : (st == 0xF1 || st == 0xF3) ? 1 : 0;
  default:
    return 2;
  }
}

uint8_t usbPacketLength(uint8_t header) {
  static const uint8_t len[16] = {0, 0, 2, 3, 3, 1, 2, 3,
                                  3, 3, 3, 3, 2, 2, 3, 1};
  return len[header & 0x0F];
}

bool Parser::feed(uint8_t b, Event &out) {
  // Realtime bytes may appear anywhere, even inside SysEx
  if (b >= 0xF8) {
    out = {EV_MESSAGE, 1, {b, 0, 0}, 0};
    return true;
  }
  if (b == 0xF0) {
    inSysex_ = true;
    sysexLength_ = 1;
    status_ = 0;
    return false;
  }
  if (inSysex_) {
    sysexLength_++;
    if (!(b & 0x80)) {
      return false;
    }
    // F7 ends the SysEx. Any other status byte also ends it (unterminated
    // SysEx) and then starts a new message; a 0-data-byte message started
    // this way (e.g. F6 tune request) is not reported.
    inSysex_ = false;
    out = {EV_SYSEX, 0, {0, 0, 0}, sysexLength_};
    if (b != 0xF7) {
      status_ = b;
      have_ = 0;
      need_ = dataBytes(b);
    }
    return true;
  }
  if (b & 0x80) {
    status_ = b;
    have_ = 0;
    need_ = dataBytes(b);
    if (need_ == 0) { // e.g. tune request
      out = {EV_MESSAGE, 1, {b, 0, 0}, 0};
      status_ = 0;
      return true;
    }
    return false;
  }
  if (!status_) {
    return false; // data byte without status
  }
  data_[have_++] = b;
  if (have_ < need_) {
    return false;
  }
  out = {EV_MESSAGE, (uint8_t)(1 + need_),
         {status_, data_[0], need_ > 1 ? data_[1] : (uint8_t)0}, 0};
  have_ = 0;
  if (status_ >= 0xF0) {
    status_ = 0; // no running status for system common
  }
  return true;
}

void formatHex(const Event &e, char *out, size_t size) {
  if (e.kind == EV_SYSEX) {
    snprintf(out, size, "F0..F7");
  } else if (e.len == 1) {
    snprintf(out, size, "%02X", e.bytes[0]);
  } else if (e.len == 2) {
    snprintf(out, size, "%02X %02X", e.bytes[0], e.bytes[1]);
  } else {
    snprintf(out, size, "%02X %02X %02X", e.bytes[0], e.bytes[1], e.bytes[2]);
  }
}

void noteName(int note, char *out) {
  static const char *names[] = {"C-", "C#", "D-", "D#", "E-", "F-",
                                "F#", "G-", "G#", "A-", "A#", "B-"};
  note = note < 0 ? 0 : (note > 127 ? 127 : note);
  snprintf(out, 6, "%s%d", names[note % 12], note / 12 - 1);
}

float noteHz(int note) { return 440.0f * powf(2.0f, (note - 69) / 12.0f); }

void describe(const Event &e, char *out, size_t size) {
  if (e.kind == EV_SYSEX) {
    snprintf(out, size, "SysEx %lu bytes", (unsigned long)e.sysexLength);
    return;
  }
  uint8_t st = e.bytes[0], d1 = e.bytes[1], d2 = e.bytes[2];
  int ch = (st & 0x0F) + 1;
  char note[6];
  switch (st & 0xF0) {
  case 0x80:
  case 0x90:
    noteName(d1, note);
    snprintf(out, size, "%s%2d %s %3d",
             ((st & 0xF0) == 0x90 && d2) ? "NoteOn " : "NoteOff", ch, note,
             d2);
    return;
  case 0xA0:
    snprintf(out, size, "PolyAT %2d %3d %3d", ch, d1, d2);
    return;
  case 0xB0:
    snprintf(out, size, "CC     %2d %3d=%3d", ch, d1, d2);
    return;
  case 0xC0:
    snprintf(out, size, "Prog   %2d %3d", ch, d1);
    return;
  case 0xD0:
    snprintf(out, size, "ChanAT %2d %3d", ch, d1);
    return;
  case 0xE0:
    snprintf(out, size, "Bend   %2d %+5d", ch, (int)((d2 << 7) | d1) - 8192);
    return;
  default:
    break;
  }
  switch (st) {
  case 0xF1: snprintf(out, size, "MTC qframe"); break;
  case 0xF2: snprintf(out, size, "SongPos %d", (d2 << 7) | d1); break;
  case 0xF3: snprintf(out, size, "SongSel %d", d1); break;
  case 0xF6: snprintf(out, size, "TuneReq"); break;
  case 0xF8: snprintf(out, size, "Clock"); break;
  case 0xFA: snprintf(out, size, "Start"); break;
  case 0xFB: snprintf(out, size, "Continue"); break;
  case 0xFC: snprintf(out, size, "Stop"); break;
  case 0xFE: snprintf(out, size, "ActSense"); break;
  case 0xFF: snprintf(out, size, "Reset"); break;
  default: snprintf(out, size, "?"); break;
  }
}

} // namespace midi
} // namespace pt
