// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SEQTRAK sound parameters: the blocks and parameters of one track's sound,
// generated from the seqtrak-editor spec (spec/address_map.json) by
// tools/gen_params.py into params_gen.cpp. Never edit params_gen.cpp by
// hand; change the spec or the generator and run it again.
//
// Raw values are the numbers in the SysEx data bytes, combined as the
// parameter's encoding says (spec/encodings.json). Display text comes from
// the value kind: a number with scale and offset, a label, a note, a pan,
// or a name from one of the spec's tables (waves, LFO destinations,
// arpeggio templates, EQ frequencies, effect data assign tables), which
// tools/gen_params.py writes into tables_gen.cpp.
//
// Insertion effect parameters mean something different for each effect
// type: effectParam() gives the definition (name, range, display) of
// parameter n of a type, from the Data List's effect parameter lists.
#pragma once
#include "seqtrak/sysex.h"
#include <stddef.h>
#include <stdint.h>

namespace seqtrak {

enum class Encoding : uint8_t {
  U7,          // one byte
  U14_7bit,    // (b0 << 7) | b1
  PairMsbLsb,  // two bytes naming an item (MSB, LSB); stored as b0 << 7 | b1
  U8Nibbles,   // (b0 << 4) | b1
  U16Nibbles,  // four nibbles
  U24_7bit,    // (b0 << 21) | (b1 << 14) | (b2 << 7) | b3
  Bitfield7,   // one byte of flags
  Packed8to7,  // text, 8-to-7 packed (the sound name)
};

enum class ValueKind : uint8_t {
  Number, Enum, Table, Note, Pan, Bitfield, String, EffectType, EffectParam,
  EffectTemplate,
  Balance, // dry/wet style: 64 = "D=W", 1 = "D63>W"; unit holds the letters
  Raw,     // the spec has no display rule: the raw number
};

struct ParamDef {
  const char *id;   // spec id, e.g. "filter_cutoff_frequency" (effect
                    // parameters: nullptr)
  const char *name; // Data List name, e.g. "Filter Cutoff Frequency"
  uint8_t offset;   // in the block
  uint8_t size;     // data bytes
  Encoding encoding;
  ValueKind kind;
  int32_t min, max, def; // raw
  // Number: shown = raw * scale / 1000 + offset / 1000, with `decimals`
  int32_t scale1000, offset1000;
  uint8_t decimals;
  const char *unit;           // "dB", "%", or nullptr
  const char *const *labels;  // Enum: labels[raw - labelBase], may be null
  uint16_t labelCount;
  int16_t labelBase;
  int32_t specialRaw;         // a raw value with its own text ("off"), or -1
  const char *special;
  const char *table;          // Table: the spec table's name
  uint8_t paramNo;            // EffectParam: effect parameter number 1..24
};

// A name per raw value: names[raw - base]
struct NameTable {
  const char *id; // "waves", "eq3band_freq", "effect_data_assign/4" ...
  int16_t base;
  uint16_t count;
  const char *const *names;
  const char *unit; // appended to the name, or nullptr
};

// The parameters of an effect type (ParamDef with offset = parameter no.)
struct EffectParamList {
  const ParamDef *params;
  uint8_t count;
};

struct EffectType {
  uint8_t msb, lsb; // the Type value, sent as (MSB, LSB)
  const char *name;
  const char *category;
  int16_t singleList; // kEffectParamLists index for insertion/master, or -1
  int16_t sendList;   // ... for the send effects, or -1
};

extern const NameTable kNameTables[];
extern const uint8_t kNumNameTables;
extern const EffectParamList kEffectParamLists[];
extern const uint8_t kNumEffectParamLists;
extern const EffectType kEffectTypes[];
extern const uint8_t kNumEffectTypes;

const NameTable *findTable(const char *id);
// The name of a raw value, or nullptr outside the table
const char *tableName(const NameTable &t, int32_t raw);
// Effect type by its raw Type value (MSB << 7 | LSB), or nullptr
const EffectType *findEffectType(int32_t raw);
// Parameter `no` (1..24) of an insertion effect type, or nullptr when the
// type doesn't use it
const ParamDef *effectParam(const EffectType &type, int no);

// Address of a block: high byte, and mid = midConst | (var << shift) ...
// Variables: 'p' = part (track 0..10), 'e' = element 0..7, 'o' = operator 0..3.
struct BlockVar {
  char name;
  uint8_t shift;
  uint8_t bits;
};

struct BlockDef {
  const char *id; // spec id, e.g. "awm_element_osc"
  const char *title;
  uint8_t high;
  uint8_t midConst;
  BlockVar vars[2];
  uint8_t numVars;
  uint8_t size; // data bytes
  const ParamDef *params;
  uint16_t numParams;
  uint8_t instances; // how many per sound: 8 elements, 4 operators, else 1
  uint16_t partMask; // bit p set: part p has this block (DX blocks: part 9)
  const uint8_t *defaults; // `size` bytes: the Data List's init values
};

static const uint8_t DX_PART = 9;

extern const BlockDef kSoundBlocks[];
extern const uint8_t kNumSoundBlocks;
extern const char kSpecCommit[]; // seqtrak-editor commit the tables came from

const BlockDef *findBlock(const char *id);
const ParamDef *findParam(const BlockDef &block, const char *id);

// Address of instance `index` (element or operator; 0 otherwise) of a block
// for `part`.
Address blockAddress(const BlockDef &block, uint8_t part, uint8_t index);
// The reverse: which block, part and index an address belongs to.
// Returns nullptr for an address outside the sound blocks.
const BlockDef *blockAt(const Address &a, uint8_t &part, uint8_t &index);

// Raw value from a block's data bytes, and back
int32_t decodeValue(const ParamDef &p, const uint8_t *blockData);
void encodeValue(const ParamDef &p, int32_t raw, uint8_t *blockData);
// The data bytes of one value, for a parameter change (returns the count)
size_t valueBytes(const ParamDef &p, int32_t raw, uint8_t *out);
// Text for a raw value: "-12.5dB", "Saw", "C3", "L12", "CF3 Stretch Sw St".
// An EffectParam without its type shows "#raw"; SoundImage::format()
// knows the type.
void formatValue(const ParamDef &p, int32_t raw, char *out, size_t size);

} // namespace seqtrak
