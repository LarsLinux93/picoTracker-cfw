// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Yamaha SEQTRAK System Exclusive messages: build, parse and check them.
//
// Sources: SEQTRAK Data List p.111-116 (message formats) and the
// seqtrak-editor spec (spec/protocol.json, docs/flows.md), including the
// hardware-confirmed details:
//   - checksum = model 0C + address + data, without the byte count
//     (GAPS.md #35)
//   - names are UTF-8, packed 8-to-7 (GAPS.md #36)
//
// No hardware dependencies: functions take and return byte arrays, so this
// builds on a PC for the unit tests (test/) and on the picoTracker.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace seqtrak {

static const uint8_t YAMAHA_ID = 0x43;
static const uint8_t GROUP_HIGH = 0x7F;
static const uint8_t GROUP_LOW = 0x1C;
static const uint8_t MODEL_ID = 0x0C;

// Longest message this library builds or the assembler keeps. The largest
// documented block is 128 data bytes, which makes a 141-byte bulk dump.
static const size_t MAX_MESSAGE = 256;

static const int NUM_TRACKS = 11; // parts 0..10 = MIDI channels 1..11

struct Address {
  uint8_t high, mid, low;
};

// --- Addresses used by the monitor (spec/address_map.json) ---
// System / General: USB MIDI Transmit System Exclusive Message (Off, On).
inline Address usbSysexTransmit() { return {0x00, 0x00, 0x10}; }
// Project Track / General of part p, parameter at `offset`.
// Pattern Select = offset 0x0F (0..5 = pattern 1..6), Mute = 0x29.
inline Address trackGeneral(uint8_t part, uint8_t offset) {
  return {0x30, (uint8_t)(0x50 | part), offset};
}
// Project Common / General, parameter at `offset`.
// Solo Track = offset 0x68 (0 = off, 1..11 = track 1..11).
inline Address projectGeneral(uint8_t offset) { return {0x30, 0x40, offset}; }
// Sound Common / Name block of part p (100 bytes of packed name).
inline Address soundName(uint8_t part) { return {0x31, part, 0x00}; }
// Bulk Header / Footer of the sound edit buffer of part p. A Dump Request
// to the header address answers with the whole sound (docs/flows.md, 3).
inline Address soundEditHeader(uint8_t part) { return {0x11, 0x02, part}; }
inline Address soundEditFooter(uint8_t part) { return {0x12, 0x02, part}; }

static const uint8_t TRACK_PATTERN_SELECT = 0x0F;
static const uint8_t TRACK_MUTE = 0x29;
static const uint8_t PROJECT_SOLO_TRACK = 0x68;

// --- Building messages. Each writes into `out` and returns its length. ---

// F0 7E 7F 06 01 F7 (universal identity request)
size_t identityRequest(uint8_t *out);
// F0 43 1n 7F 1C 0C ah am al dd.. F7
size_t parameterChange(uint8_t *out, Address a, const uint8_t *data,
                       size_t count, uint8_t device = 0);
// F0 43 2n 7F 1C 0C ah am al F7
size_t dumpRequest(uint8_t *out, Address a, uint8_t device = 0);
// F0 43 3n 7F 1C 0C ah am al F7
size_t parameterRequest(uint8_t *out, Address a, uint8_t device = 0);
// F0 43 0n 7F 1C bh bl 0C ah am al dd.. cc F7. Returns 0 if it won't fit.
size_t bulkDump(uint8_t *out, Address a, const uint8_t *data, size_t count,
                uint8_t device = 0);

// Yamaha checksum: the value that makes the low 7 bits of the sum zero.
uint8_t checksum(const uint8_t *bytes, size_t count);

// --- Parsing ---

enum class Kind : uint8_t {
  Invalid,          // not F0 .. F7, or too short
  Identity,         // identity reply (any maker; see isSeqtrak)
  Bulk,             // bulk dump
  Parameter,        // parameter change
  DumpRequest,      // dump request
  ParameterRequest, // parameter request
  Other,            // some other SysEx
};

struct Message {
  Kind kind = Kind::Invalid;
  uint8_t device = 0;
  Address address = {0, 0, 0};
  const uint8_t *data = nullptr; // points into the parsed buffer
  size_t dataLength = 0;
  bool checksumOk = false; // Bulk only
  bool isSeqtrak = false;  // Identity only: family 64 06
  uint8_t version = 0;     // Identity only: mm, version = 1 + mm / 10
};

// `msg` is one complete message from F0 to F7. The result points into it.
Message parse(const uint8_t *msg, size_t length);

// Undo Yamaha's 8-to-7 packing: groups of 8 bytes, the first one holding
// bit 7 of the next 7 (bit i for byte i). Returns bytes written.
size_t unpack7(const uint8_t *in, size_t count, uint8_t *out, size_t max);

// Decode a packed name field into a NUL-terminated string. Bytes outside
// printable ASCII (the screen font has nothing else) become '?'.
void decodeName(const uint8_t *field, size_t count, char *out, size_t size);

// Collects the bytes of one SysEx message from a MIDI byte stream.
// Realtime bytes (F8..FF) inside a message are skipped, as MIDI allows.
class Assembler {
public:
  // Returns true when a complete message (F0..F7) is ready in data().
  bool feed(uint8_t byte);
  const uint8_t *data() const { return buf_; }
  size_t length() const { return len_; }
  // The last message was longer than MAX_MESSAGE and was cut off.
  bool overflowed() const { return overflow_; }

private:
  uint8_t buf_[MAX_MESSAGE];
  size_t len_ = 0;
  bool active_ = false;
  bool overflow_ = false;
};

} // namespace seqtrak
