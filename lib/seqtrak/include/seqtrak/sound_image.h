// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SoundImage: every block of one track's sound in memory (about 2 KB).
//
// Fill it from the SEQTRAK with a whole-sound dump request
// (dumpRequest(soundEditHeader(part)), docs/flows.md 3): the SEQTRAK answers
// with one bulk dump per block, and absorb() keeps those of this part.
// Parameter changes the SEQTRAK sends back (it echoes edits) are absorbed
// too. set() changes a value here and builds the parameter change that
// sends it to the SEQTRAK.
#pragma once
#include "seqtrak/params.h"
#include "seqtrak/sysex.h"

namespace seqtrak {

// Bytes of all sound blocks of one part: Sound Common (name, general,
// insertion A/B, LFO, arpeggiator), 8 AWM2 elements x 2 blocks, DX common
// and 4 operators. The unit tests check it against the tables.
static const size_t SOUND_IMAGE_BYTES = 1985;
// Number of block instances (1 per Sound Common block, 8 per element
// block, 4 operators): one bit each in received()
static const int SOUND_IMAGE_SLOTS = 27;

class SoundImage {
public:
  SoundImage() { reset(0); }

  // Empty image for `part` (0..10), holding the Data List's init values
  void reset(uint8_t part);
  uint8_t part() const { return part_; }

  // Take a parsed message if it is a bulk dump or parameter change of one
  // of this part's blocks. Returns true if it was used.
  bool absorb(const Message &m);

  // Block data of one instance (element / operator `index`, else 0)
  const uint8_t *data(const BlockDef &b, uint8_t index) const;
  uint8_t *data(const BlockDef &b, uint8_t index);

  int32_t get(const BlockDef &b, uint8_t index, const ParamDef &p) const;
  // Set a value (clamped to the parameter's range) and write the parameter
  // change that sends it into `out` (MAX_MESSAGE bytes). Returns its length.
  size_t set(const BlockDef &b, uint8_t index, const ParamDef &p, int32_t raw,
             uint8_t *out, uint8_t device = 0);

  // Value text that may depend on other values of the sound: insertion
  // effect parameters (by the block's effect type), user waves, the name
  void format(const BlockDef &b, uint8_t index, const ParamDef &p, char *out,
              size_t size) const;
  // For an insertion effect parameter: what it is for the block's current
  // effect type (name, range, display), or nullptr if the type has no such
  // parameter. Any other parameter: itself.
  const ParamDef *meaning(const BlockDef &b, uint8_t index,
                          const ParamDef &p) const;

  // Bulk dumps received since reset(), and how many this part has
  bool received(const BlockDef &b, uint8_t index) const;
  int receivedCount() const;
  int expectedCount() const;
  // Bulks that matched this part but had a bad checksum or wrong size
  int rejected() const { return rejected_; }

  // Slot number (0..SOUND_IMAGE_SLOTS-1) and byte offset of an instance
  static int slot(const BlockDef &b, uint8_t index);
  static size_t offset(const BlockDef &b, uint8_t index);

private:
  uint8_t bytes_[SOUND_IMAGE_BYTES];
  uint32_t received_ = 0;
  uint8_t part_ = 0;
  int rejected_ = 0;
};

} // namespace seqtrak
