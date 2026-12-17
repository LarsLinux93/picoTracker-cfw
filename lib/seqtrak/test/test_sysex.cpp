// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Unit tests for lib/seqtrak, run on a PC (no picoTracker needed):
//
//   lib/seqtrak/test/run.sh
//
// Test vectors come from seqtrak-editor docs/flows.md (captured from a
// SEQTRAK) and hardware findings (GAPS.md #35, #36).
#include "seqtrak/sysex.h"
#include <stdio.h>
#include <string.h>

using namespace seqtrak;

static int failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                   \
      failures++;                                                              \
    }                                                                          \
  } while (0)

static bool same(const uint8_t *a, size_t na, const uint8_t *b, size_t nb) {
  return na == nb && memcmp(a, b, na) == 0;
}

static void testBuilders() {
  uint8_t out[MAX_MESSAGE];

  static const uint8_t id[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
  CHECK(same(out, identityRequest(out), id, sizeof(id)));

  // flows.md: whole-sound dump request for SYNTH 1 (part 7)
  static const uint8_t req[] = {0xF0, 0x43, 0x20, 0x7F, 0x1C,
                                0x0C, 0x11, 0x02, 0x07, 0xF7};
  CHECK(same(out, dumpRequest(out, soundEditHeader(7)), req, sizeof(req)));

  // Turn on USB SysEx transmit (System 00 00 10 = 01)
  static const uint8_t on[] = {0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C,
                               0x00, 0x00, 0x10, 0x01, 0xF7};
  uint8_t one = 1;
  CHECK(same(out, parameterChange(out, usbSysexTransmit(), &one, 1), on,
             sizeof(on)));

  // Pattern Select of track 9 (part 8) = pattern 3
  static const uint8_t pat[] = {0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C,
                                0x30, 0x58, 0x0F, 0x02, 0xF7};
  uint8_t two = 2;
  CHECK(same(out,
             parameterChange(out, trackGeneral(8, TRACK_PATTERN_SELECT), &two,
                             1),
             pat, sizeof(pat)));
}

static void testBulk() {
  // flows.md: Bulk Header and Footer captured from a SEQTRAK
  static const uint8_t headerMsg[] = {0xF0, 0x43, 0x00, 0x7F, 0x1C,
                                      0x00, 0x04, 0x0C, 0x11, 0x02,
                                      0x07, 0x5A, 0xF7};
  uint8_t out[MAX_MESSAGE];
  CHECK(same(out, bulkDump(out, soundEditHeader(7), nullptr, 0), headerMsg,
             sizeof(headerMsg)));
  Message m = parse(headerMsg, sizeof(headerMsg));
  CHECK(m.kind == Kind::Bulk);
  CHECK(m.checksumOk);
  CHECK(m.address.high == 0x11 && m.address.mid == 0x02 && m.address.low == 7);
  CHECK(m.dataLength == 0);

  static const uint8_t footerMsg[] = {0xF0, 0x43, 0x00, 0x7F, 0x1C,
                                      0x00, 0x04, 0x0C, 0x12, 0x02,
                                      0x07, 0x59, 0xF7};
  CHECK(parse(footerMsg, sizeof(footerMsg)).checksumOk);

  // flows.md: FM dx_common at defaults, checksum 21
  static const uint8_t dx[] = {0x00, 0x00, 0x42, 0x00, 0x00, 0x40, 0x00, 0x00,
                               0x00, 0x00, 0x40, 0x40, 0x40, 0x40, 0x40, 0x40,
                               0x40, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
  size_t n = bulkDump(out, {0x48, 0x09, 0x00}, dx, sizeof(dx));
  CHECK(n == sizeof(dx) + 13);
  CHECK(out[5] == 0x00 && out[6] == 0x1C); // byte count 28
  CHECK(out[n - 2] == 0x21);
  Message d = parse(out, n);
  CHECK(d.kind == Kind::Bulk && d.checksumOk && d.dataLength == sizeof(dx));

  out[12] ^= 0x01; // corrupt one data byte
  CHECK(!parse(out, n).checksumOk);
}

static void testParse() {
  static const uint8_t reply[] = {0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x43, 0x00, 0x41,
                                  0x64, 0x06, 0x03, 0x00, 0x00, 0x7F, 0xF7};
  Message m = parse(reply, sizeof(reply));
  CHECK(m.kind == Kind::Identity && m.isSeqtrak && m.version == 3);

  static const uint8_t prm[] = {0xF0, 0x43, 0x10, 0x7F, 0x1C, 0x0C,
                                0x30, 0x58, 0x0F, 0x02, 0xF7};
  Message p = parse(prm, sizeof(prm));
  CHECK(p.kind == Kind::Parameter && p.dataLength == 1 && p.data[0] == 2);
  CHECK(p.address.mid == 0x58);

  static const uint8_t junk[] = {0xF0, 0x41, 0x10, 0x00, 0xF7};
  CHECK(parse(junk, sizeof(junk)).kind == Kind::Invalid); // too short
  static const uint8_t other[] = {0xF0, 0x41, 0x10, 0x42, 0x12, 0x00, 0xF7};
  CHECK(parse(other, sizeof(other)).kind == Kind::Other);
}

static void testNames() {
  // GAPS #36: "hats08" arrives as 00 68 61 74 73 30 38 00
  uint8_t field[100] = {0x00, 0x68, 0x61, 0x74, 0x73, 0x30, 0x38, 0x00};
  char name[32];
  decodeName(field, sizeof(field), name, sizeof(name));
  CHECK(strcmp(name, "hats08") == 0);

  // A name longer than 7 bytes spans two groups
  uint8_t two[16] = {0x00, 'k', 'i', 'c', 'k', 's', '-', 'l',
                     0x00, 'o', 'n', 'g', 0x00};
  decodeName(two, sizeof(two), name, sizeof(name));
  CHECK(strcmp(name, "kicks-long") == 0);

  // Bit 7 set (non-ASCII) shows as '?'; output is cut to fit
  uint8_t hi[8] = {0x01, 0x43, 'a', 'b', 0x00};
  decodeName(hi, sizeof(hi), name, sizeof(name));
  CHECK(strcmp(name, "?ab") == 0);
  decodeName(two, sizeof(two), name, 5);
  CHECK(strcmp(name, "kick") == 0);
}

static void testAssembler() {
  Assembler a;
  static const uint8_t stream[] = {0x90, 0x3C, 0x64, 0xF0, 0x7E, 0xF8,
                                   0x7F, 0x06, 0x01, 0xF7, 0xF8};
  int done = 0;
  for (uint8_t b : stream) {
    if (a.feed(b)) {
      done++;
      static const uint8_t id[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
      CHECK(same(a.data(), a.length(), id, sizeof(id))); // clock skipped
      CHECK(!a.overflowed());
    }
  }
  CHECK(done == 1);

  // Unterminated SysEx followed by a note: dropped
  Assembler b;
  static const uint8_t broken[] = {0xF0, 0x43, 0x10, 0x90, 0x3C, 0x64, 0xF7};
  int got = 0;
  for (uint8_t x : broken) {
    got += b.feed(x);
  }
  CHECK(got == 0);

  // Too long: reported as overflowed
  Assembler c;
  c.feed(0xF0);
  for (int i = 0; i < 400; i++) {
    c.feed(0x01);
  }
  CHECK(c.feed(0xF7));
  CHECK(c.overflowed());
}

int main() {
  testBuilders();
  testBulk();
  testParse();
  testNames();
  testAssembler();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("all seqtrak sysex tests passed\n");
  return 0;
}
