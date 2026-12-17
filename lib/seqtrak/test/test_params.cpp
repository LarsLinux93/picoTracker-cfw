// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Unit tests for the generated parameter tables and SoundImage (PC only):
//
//   lib/seqtrak/test/run.sh
#include "seqtrak/params.h"
#include "seqtrak/sound_image.h"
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

static const BlockDef &block(const char *id) {
  const BlockDef *b = findBlock(id);
  if (!b) {
    printf("FAIL no block %s\n", id);
    failures++;
    return kSoundBlocks[0];
  }
  return *b;
}

static const ParamDef &param(const BlockDef &b, const char *id) {
  const ParamDef *p = findParam(b, id);
  if (!p) {
    printf("FAIL no param %s.%s\n", b.id, id);
    failures++;
    return b.params[0];
  }
  return *p;
}

static bool text(const ParamDef &p, int32_t raw, const char *want) {
  char out[32];
  formatValue(p, raw, out, sizeof(out));
  if (strcmp(out, want) != 0) {
    printf("  %s %ld -> \"%s\", want \"%s\"\n", p.id, (long)raw, out, want);
    return false;
  }
  return true;
}

static void testTables() {
  CHECK(kNumSoundBlocks == 10);
  CHECK(strlen(kSpecCommit) == 40);
  size_t bytes = 0;
  int slots = 0, params = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    const BlockDef &b = kSoundBlocks[i];
    bytes += (size_t)b.size * b.instances;
    slots += b.instances;
    params += b.numParams;
    for (int j = 0; j < b.numParams; j++) {
      const ParamDef &p = b.params[j];
      CHECK(p.offset + p.size <= b.size);
      CHECK(p.min <= p.max);
      if (p.kind != ValueKind::String) {
        CHECK(p.def >= p.min && p.def <= p.max);
      }
      if (p.kind == ValueKind::Enum) {
        CHECK(p.labels && p.labelCount > 0);
      }
    }
  }
  CHECK(bytes == SOUND_IMAGE_BYTES);
  CHECK(slots == SOUND_IMAGE_SLOTS);
  CHECK(params == 333);
}

static void testAddresses() {
  // Data List p.119-122: Sound Common 31 xp 00, AWM element 41/42 ep 00,
  // DX 48 09 00 and 49 o9 00
  Address a = blockAddress(block("sound_general"), 7, 0);
  CHECK(a.high == 0x31 && a.mid == 0x17 && a.low == 0);
  a = blockAddress(block("awm_element_filter"), 10, 3);
  CHECK(a.high == 0x42 && a.mid == 0x3A);
  a = blockAddress(block("dx_operator"), DX_PART, 2);
  CHECK(a.high == 0x49 && a.mid == 0x29);

  // Every block, part and instance maps back to itself
  int checked = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    const BlockDef &b = kSoundBlocks[i];
    for (uint8_t p = 0; p < NUM_TRACKS; p++) {
      if (!(b.partMask & (1u << p))) {
        continue;
      }
      for (uint8_t n = 0; n < b.instances; n++) {
        uint8_t part = 99, index = 99;
        const BlockDef *back = blockAt(blockAddress(b, p, n), part, index);
        CHECK(back == &b && part == p && index == n);
        checked++;
      }
    }
  }
  CHECK(checked > 200);

  uint8_t part, index;
  CHECK(blockAt({0x31, 0x5A, 0}, part, index) == nullptr); // arp, part 10
  CHECK(blockAt({0x41, 0x09, 0}, part, index) == nullptr); // element, DX part
  CHECK(blockAt({0x30, 0x40, 0}, part, index) == nullptr); // project
}

static void testFormat() {
  const BlockDef &gen = block("sound_general");
  const BlockDef &osc = block("awm_element_osc");
  const BlockDef &lfo = block("sound_lfo");
  CHECK(text(param(gen, "pan"), 64, "C"));
  CHECK(text(param(gen, "pan"), 1, "L63"));
  CHECK(text(param(gen, "pan"), 127, "R63"));
  CHECK(text(param(gen, "detune"), 128, "0Hz"));
  CHECK(text(param(gen, "detune"), 129, "0.1Hz"));
  CHECK(text(param(gen, "detune"), 0, "-12.8Hz"));
  CHECK(text(param(gen, "3bandeq_low_gain"), 32, "-12dB"));
  CHECK(text(param(gen, "3bandeq_low_gain"), 65, "0.375dB"));
  CHECK(text(param(gen, "note_shift"), 40, "-24st"));
  CHECK(text(param(gen, "mono_poly_mode"), 1, "Poly"));
  CHECK(text(param(gen, "micro_tuning_root"), 9, "A"));
  CHECK(text(param(gen, "insertion_fx_switch"), 3, "12"));
  CHECK(text(param(gen, "insertion_fx_switch"), 2, "-2"));
  CHECK(text(param(osc, "note_limit_low"), 60, "C3"));
  CHECK(text(param(osc, "note_limit_low"), 0, "C-2"));
  CHECK(text(param(osc, "note_limit_high"), 127, "G8"));
  CHECK(text(param(osc, "alternate_group"), 0, "off"));
  CHECK(text(param(osc, "alternate_group"), 3, "3"));
  CHECK(text(param(osc, "element_group_number"), 0, "1"));
  CHECK(text(param(osc, "wave_select"), 1, "User"));
  CHECK(text(param(osc, "wave_number"), 37, "EP3 Soft2+"));
  CHECK(text(param(osc, "wave_number"), 4000, "#4000"));
  CHECK(text(param(osc, "lfo_box_switch"), 5, "1-3"));
  CHECK(text(param(osc, "pitch_key_follow_sensitivity"), 96, "100%"));
  CHECK(text(param(osc, "pitch_key_follow_sensitivity"), 65, "3.125%"));
  CHECK(text(param(lfo, "lfo_hold_time"), 127, "Hold"));
  CHECK(text(param(block("sound_insertion_b"), "insertion_b_type"), 13 * 128 + 47,
             "LP-HP FILTER"));
  CHECK(text(param(block("sound_insertion_a"), "insertion_a_type"), 1 * 128 + 2,
             "SPX HALL"));
  CHECK(text(param(block("sound_insertion_a"), "insertion_a_type"), 127 * 128,
             "127/0"));
  CHECK(text(param(gen, "3bandeq_low_frequency"), 64, "84.0Hz"));
  CHECK(text(param(lfo, "lfo_box1_destination"), 0,
             "Insertion Effect A Parameter 1"));
  CHECK(text(param(block("sound_arpeggiator"), "arp_template"), 1, "Up"));
  CHECK(text(param(block("dx_operator"), "freq_mode"), 1, "FIXED"));
}

static void testEffects() {
  // Insertion A = SPX HALL (Data List p.61, parameters p.64)
  static SoundImage img;
  img.reset(7);
  const BlockDef &ins = block("sound_insertion_a");
  uint8_t msg[MAX_MESSAGE];
  img.set(ins, 0, param(ins, "insertion_a_type"), 1 * 128 + 2, msg);
  const ParamDef &p1 = param(ins, "insertion_a_parameter_1");
  const ParamDef *m = img.meaning(ins, 0, p1);
  CHECK(m && strcmp(m->name, "Reverb Time") == 0);
  const ParamDef *m10 = img.meaning(ins, 0, param(ins, "insertion_a_parameter_10"));
  CHECK(m10 && strcmp(m10->name, "Dry/Wet Balance") == 0);
  CHECK(m10 && text(*m10, 64, "D=W") && text(*m10, 1, "D63>W") &&
        text(*m10, 127, "D<W63"));
  // A parameter SPX HALL doesn't use
  CHECK(img.meaning(ins, 0, param(ins, "insertion_a_parameter_24")) == nullptr);
  char out[32];
  img.format(ins, 0, param(ins, "insertion_a_parameter_24"), out, sizeof(out));
  CHECK(strcmp(out, "-") == 0);
  // Reverb Time by data assign table 4
  img.set(ins, 0, p1, 0, msg);
  img.format(ins, 0, p1, out, sizeof(out));
  const NameTable *t4 = findTable("effect_data_assign/4");
  CHECK(t4 && strcmp(tableName(*t4, 0), "0.3") == 0);
  CHECK(strcmp(out, "0.3s") == 0);
  // set() clamps to the effect parameter's own range (0..69)
  img.set(ins, 0, p1, 500, msg);
  CHECK(img.get(ins, 0, p1) == 69);

  // Every effect type's list exists; every table a parameter names exists
  for (int i = 0; i < kNumEffectTypes; i++) {
    CHECK(kEffectTypes[i].singleList < kNumEffectParamLists);
    CHECK(kEffectTypes[i].sendList < kNumEffectParamLists);
  }
  for (int i = 0; i < kNumEffectParamLists; i++) {
    for (int j = 0; j < kEffectParamLists[i].count; j++) {
      const ParamDef &p = kEffectParamLists[i].params[j];
      CHECK(p.kind != ValueKind::Table || findTable(p.table));
    }
  }
  for (int i = 0; i < kNumSoundBlocks; i++) {
    for (int j = 0; j < kSoundBlocks[i].numParams; j++) {
      const ParamDef &p = kSoundBlocks[i].params[j];
      CHECK(p.kind != ValueKind::Table || findTable(p.table));
    }
  }

  // The wave name of a User wave
  const BlockDef &osc = block("awm_element_osc");
  img.set(osc, 0, param(osc, "wave_select"), 1, msg);
  img.set(osc, 0, param(osc, "wave_number"), 5, msg);
  img.format(osc, 0, param(osc, "wave_number"), out, sizeof(out));
  CHECK(strcmp(out, "User 5") == 0);
}

static void testEncodings() {
  uint8_t data[128] = {0};
  const ParamDef &detune = param(block("sound_general"), "detune");
  encodeValue(detune, 0x81, data);
  CHECK(data[detune.offset] == 0x08 && data[detune.offset + 1] == 0x01);
  CHECK(decodeValue(detune, data) == 0x81);

  const ParamDef &wave = param(block("awm_element_osc"), "wave_number");
  encodeValue(wave, 300, data);
  CHECK(data[wave.offset] == 2 && data[wave.offset + 1] == 44);
  CHECK(decodeValue(wave, data) == 300);

  const ParamDef &type = param(block("sound_insertion_b"), "insertion_b_type");
  encodeValue(type, 13 * 128 + 47, data);
  CHECK(data[type.offset] == 13 && data[type.offset + 1] == 47);
}

static void testDefaults() {
  // The default image of each block (Data List init values) decodes to
  // the parameter defaults, where the spec has both.
  int differ = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    const BlockDef &b = kSoundBlocks[i];
    for (int j = 0; j < b.numParams; j++) {
      const ParamDef &p = b.params[j];
      if (p.kind != ValueKind::String && decodeValue(p, b.defaults) != p.def) {
        differ++;
      }
    }
  }
  CHECK(differ == 0);
}

static void testImage() {
  static SoundImage img; // static: 2 KB
  img.reset(7);
  CHECK(img.part() == 7);
  CHECK(img.receivedCount() == 0);
  CHECK(img.expectedCount() == 6 + 16); // Sound Common incl. arp, 8 x 2

  const BlockDef &filt = block("awm_element_filter");
  const ParamDef &cutoff = param(filt, "filter_cutoff_frequency");
  CHECK(img.get(filt, 2, cutoff) == cutoff.def);

  // A bulk dump of element 3's filter block of part 7
  uint8_t data[128];
  memcpy(data, filt.defaults, filt.size);
  encodeValue(cutoff, 200, data);
  uint8_t msg[MAX_MESSAGE];
  size_t n = bulkDump(msg, blockAddress(filt, 7, 2), data, filt.size);
  CHECK(n == (size_t)filt.size + 13);
  CHECK(img.absorb(parse(msg, n)));
  CHECK(img.get(filt, 2, cutoff) == 200);
  CHECK(img.get(filt, 1, cutoff) == cutoff.def);
  CHECK(img.received(filt, 2) && !img.received(filt, 1));
  CHECK(img.receivedCount() == 1);

  // Another part's bulk is not ours
  n = bulkDump(msg, blockAddress(filt, 8, 2), data, filt.size);
  CHECK(!img.absorb(parse(msg, n)));
  // A bad checksum is rejected
  n = bulkDump(msg, blockAddress(filt, 7, 3), data, filt.size);
  msg[n - 2] ^= 1;
  CHECK(!img.absorb(parse(msg, n)));
  CHECK(img.rejected() == 1);

  // set() changes the image and builds the parameter change
  n = img.set(filt, 2, cutoff, 0x20, msg);
  Message m = parse(msg, n);
  CHECK(m.kind == Kind::Parameter);
  CHECK(m.address.high == 0x42 && m.address.mid == 0x27 &&
        m.address.low == cutoff.offset);
  CHECK(img.get(filt, 2, cutoff) == 0x20);
  // clamped to the range
  img.set(filt, 2, cutoff, 1000, msg);
  CHECK(img.get(filt, 2, cutoff) == cutoff.max);

  // The SEQTRAK's echo of a parameter change is absorbed
  uint8_t v[2] = {0x01, 0x11};
  Address a = blockAddress(filt, 7, 5);
  a.low = cutoff.offset;
  n = parameterChange(msg, a, v, 2);
  CHECK(img.absorb(parse(msg, n)));
  CHECK(img.get(filt, 5, cutoff) == 128 + 0x11);

  // DX blocks belong to part 9 only
  img.reset(DX_PART);
  CHECK(img.expectedCount() == 6 + 1 + 4);
  const BlockDef &op = block("dx_operator");
  memcpy(data, op.defaults, op.size);
  n = bulkDump(msg, blockAddress(op, DX_PART, 3), data, op.size);
  CHECK(img.absorb(parse(msg, n)));
  img.reset(7);
  CHECK(!img.absorb(parse(msg, n)));
}

int main() {
  testTables();
  testAddresses();
  testFormat();
  testEffects();
  testEncodings();
  testDefaults();
  testImage();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("params: all tests passed\n");
  return 0;
}
