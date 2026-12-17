// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "seqtrak/params.h"
#include <stdio.h>
#include <string.h>

namespace seqtrak {

const BlockDef *findBlock(const char *id) {
  for (int i = 0; i < kNumSoundBlocks; i++) {
    if (strcmp(kSoundBlocks[i].id, id) == 0) {
      return &kSoundBlocks[i];
    }
  }
  return nullptr;
}

const ParamDef *findParam(const BlockDef &block, const char *id) {
  for (int i = 0; i < block.numParams; i++) {
    if (strcmp(block.params[i].id, id) == 0) {
      return &block.params[i];
    }
  }
  return nullptr;
}

Address blockAddress(const BlockDef &block, uint8_t part, uint8_t index) {
  uint8_t mid = block.midConst;
  for (int i = 0; i < block.numVars; i++) {
    const BlockVar &v = block.vars[i];
    uint8_t value = v.name == 'p' ? part : index;
    mid |= (uint8_t)((value & ((1 << v.bits) - 1)) << v.shift);
  }
  return {block.high, mid, 0};
}

const BlockDef *blockAt(const Address &a, uint8_t &part, uint8_t &index) {
  for (int b = 0; b < kNumSoundBlocks; b++) {
    const BlockDef &block = kSoundBlocks[b];
    if (block.high != a.high) {
      continue;
    }
    uint8_t varMask = 0, p = DX_PART, idx = 0;
    for (int i = 0; i < block.numVars; i++) {
      const BlockVar &v = block.vars[i];
      uint8_t mask = (uint8_t)(((1 << v.bits) - 1) << v.shift);
      varMask |= mask;
      uint8_t value = (a.mid & mask) >> v.shift;
      if (v.name == 'p') {
        p = value;
      } else {
        idx = value;
      }
    }
    if ((a.mid & ~varMask) != block.midConst) {
      continue;
    }
    if (p >= 16 || !(block.partMask & (1u << p)) || idx >= block.instances) {
      continue;
    }
    part = p;
    index = idx;
    return &block;
  }
  return nullptr;
}

const NameTable *findTable(const char *id) {
  if (!id) {
    return nullptr;
  }
  for (int i = 0; i < kNumNameTables; i++) {
    if (strcmp(kNameTables[i].id, id) == 0) {
      return &kNameTables[i];
    }
  }
  return nullptr;
}

const char *tableName(const NameTable &t, int32_t raw) {
  int32_t i = raw - t.base;
  if (i < 0 || i >= t.count) {
    return nullptr;
  }
  return t.names[i];
}

const EffectType *findEffectType(int32_t raw) {
  for (int i = 0; i < kNumEffectTypes; i++) {
    const EffectType &t = kEffectTypes[i];
    if (((int32_t)t.msb << 7 | t.lsb) == raw) {
      return &t;
    }
  }
  return nullptr;
}

const ParamDef *effectParam(const EffectType &type, int no) {
  if (type.singleList < 0 || type.singleList >= kNumEffectParamLists) {
    return nullptr;
  }
  const EffectParamList &l = kEffectParamLists[type.singleList];
  for (int i = 0; i < l.count; i++) {
    if (l.params[i].offset == no) {
      return &l.params[i];
    }
  }
  return nullptr;
}

// Bits per data byte of an encoding: 7, or 4 for the nibble encodings
static int bitsPerByte(Encoding e) {
  return (e == Encoding::U8Nibbles || e == Encoding::U16Nibbles) ? 4 : 7;
}

int32_t decodeValue(const ParamDef &p, const uint8_t *blockData) {
  if (p.encoding == Encoding::Packed8to7) {
    return 0;
  }
  int bits = bitsPerByte(p.encoding);
  int32_t v = 0;
  for (int i = 0; i < p.size; i++) {
    v = (v << bits) | (blockData[p.offset + i] & ((1 << bits) - 1));
  }
  return v;
}

size_t valueBytes(const ParamDef &p, int32_t raw, uint8_t *out) {
  if (p.encoding == Encoding::Packed8to7) {
    return 0;
  }
  int bits = bitsPerByte(p.encoding);
  for (int i = p.size - 1; i >= 0; i--) {
    out[i] = (uint8_t)(raw & ((1 << bits) - 1));
    raw >>= bits;
  }
  return p.size;
}

void encodeValue(const ParamDef &p, int32_t raw, uint8_t *blockData) {
  valueBytes(p, raw, blockData + p.offset);
}

static const char *const kNoteNames[12] = {"C",  "C#", "D",  "D#", "E",  "F",
                                           "F#", "G",  "G#", "A",  "A#", "B"};

// value / 10^decimals as text, with trailing zeros after the point removed
static void fixed(int64_t value, int decimals, char *out, size_t size) {
  int64_t div = 1;
  for (int i = 0; i < decimals; i++) {
    div *= 10;
  }
  const char *sign = value < 0 ? "-" : "";
  uint64_t mag = (uint64_t)(value < 0 ? -value : value);
  uint64_t whole = mag / (uint64_t)div, frac = mag % (uint64_t)div;
  if (decimals == 0 || frac == 0) {
    snprintf(out, size, "%s%llu", sign, (unsigned long long)whole);
    return;
  }
  char digits[24];
  snprintf(digits, sizeof(digits), "%0*llu", decimals & 7,
           (unsigned long long)frac);
  for (int i = decimals - 1; i > 0 && digits[i] == '0'; i--) {
    digits[i] = 0;
  }
  snprintf(out, size, "%s%llu.%s", sign, (unsigned long long)whole, digits);
}

void formatValue(const ParamDef &p, int32_t raw, char *out, size_t size) {
  if (!size) {
    return;
  }
  if (p.specialRaw >= 0 && raw == p.specialRaw && p.special) {
    snprintf(out, size, "%s", p.special);
    return;
  }
  switch (p.kind) {
  case ValueKind::Number: {
    // shown * 1000 = raw * scale1000 + offset1000; round to `decimals`
    int64_t v = (int64_t)raw * p.scale1000 + p.offset1000;
    int64_t div = 1000;
    for (int i = 0; i < p.decimals; i++) {
      div /= 10;
    }
    int64_t q = (v >= 0 ? v + div / 2 : v - div / 2) / div;
    char num[48];
    fixed(q, p.decimals, num, sizeof(num));
    snprintf(out, size, "%s%s", num, p.unit ? p.unit : "");
    return;
  }
  case ValueKind::Enum: {
    int idx = raw - p.labelBase;
    if (p.labels && idx >= 0 && idx < p.labelCount && p.labels[idx]) {
      snprintf(out, size, "%s", p.labels[idx]);
    } else {
      snprintf(out, size, "#%ld", (long)raw);
    }
    return;
  }
  case ValueKind::Note:
    if (raw >= 0 && raw <= 127) {
      snprintf(out, size, "%s%d", kNoteNames[raw % 12], (int)(raw / 12) - 2);
    } else {
      snprintf(out, size, "#%ld", (long)raw);
    }
    return;
  case ValueKind::Pan: {
    int d = raw - 64;
    if (d == 0) {
      snprintf(out, size, "C");
    } else {
      snprintf(out, size, "%c%d", d < 0 ? 'L' : 'R', d < 0 ? -d : d);
    }
    return;
  }
  case ValueKind::Bitfield: {
    // One character per bit, bit 0 first: its number when set, '-' when not
    int bits = 0;
    while ((1 << bits) <= p.max && bits < 7) {
      bits++;
    }
    size_t n = 0;
    for (int i = 0; i < bits && n + 1 < size; i++) {
      out[n++] = (raw >> i) & 1 ? (char)('1' + i) : '-';
    }
    out[n] = 0;
    return;
  }
  case ValueKind::EffectType: {
    const EffectType *t = findEffectType(raw);
    if (t) {
      snprintf(out, size, "%s", t->name);
    } else {
      snprintf(out, size, "%ld/%ld", (long)(raw >> 7), (long)(raw & 0x7F));
    }
    return;
  }
  case ValueKind::Table: {
    const NameTable *t = findTable(p.table);
    const char *name = t ? tableName(*t, raw) : nullptr;
    if (name) {
      // A unit goes after a bare number ("30.0" s, "8.0k" Hz), not after
      // a word ("THRU(20)", "Off", "1000.0ms")
      const char *unit = p.unit ? p.unit : t->unit;
      size_t n = strlen(name);
      char last = n ? name[n - 1] : 0;
      bool bare = (last >= '0' && last <= '9') || last == 'k';
      snprintf(out, size, "%s%s", name, unit && bare ? unit : "");
    } else {
      snprintf(out, size, "#%ld", (long)raw);
    }
    return;
  }
  case ValueKind::Balance: {
    // 1 = D63>W, 64 = D=W, 127 = D<W63 (unit = the two letters)
    char l = p.unit ? p.unit[0] : 'D', r = p.unit ? p.unit[1] : 'W';
    int d = raw - 64;
    if (d == 0) {
      snprintf(out, size, "%c=%c", l, r);
    } else if (d < 0) {
      snprintf(out, size, "%c%d>%c", l, -d, r);
    } else {
      snprintf(out, size, "%c<%c%d", l, r, d);
    }
    return;
  }
  case ValueKind::String:
    out[0] = 0;
    return;
  default: // EffectParam (type unknown here), EffectTemplate, Raw
    snprintf(out, size, "#%ld", (long)raw);
    return;
  }
}

} // namespace seqtrak
