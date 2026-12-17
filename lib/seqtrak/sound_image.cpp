// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "seqtrak/sound_image.h"
#include <string.h>

namespace seqtrak {

int SoundImage::slot(const BlockDef &b, uint8_t index) {
  int s = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    if (&kSoundBlocks[i] == &b) {
      return index < b.instances ? s + index : -1;
    }
    s += kSoundBlocks[i].instances;
  }
  return -1;
}

size_t SoundImage::offset(const BlockDef &b, uint8_t index) {
  size_t o = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    if (&kSoundBlocks[i] == &b) {
      return o + (size_t)index * b.size;
    }
    o += (size_t)kSoundBlocks[i].size * kSoundBlocks[i].instances;
  }
  return 0;
}

void SoundImage::reset(uint8_t part) {
  part_ = part;
  received_ = 0;
  rejected_ = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    const BlockDef &b = kSoundBlocks[i];
    for (uint8_t n = 0; n < b.instances; n++) {
      memcpy(bytes_ + offset(b, n), b.defaults, b.size);
    }
  }
}

const uint8_t *SoundImage::data(const BlockDef &b, uint8_t index) const {
  return bytes_ + offset(b, index);
}

uint8_t *SoundImage::data(const BlockDef &b, uint8_t index) {
  return bytes_ + offset(b, index);
}

bool SoundImage::absorb(const Message &m) {
  if (m.kind != Kind::Bulk && m.kind != Kind::Parameter) {
    return false;
  }
  uint8_t part, index;
  const BlockDef *b = blockAt(m.address, part, index);
  if (!b || part != part_) {
    return false;
  }
  if (m.kind == Kind::Bulk) {
    if (!m.checksumOk || m.address.low != 0 || m.dataLength != b->size) {
      rejected_++;
      return false;
    }
    memcpy(data(*b, index), m.data, b->size);
    received_ |= 1u << slot(*b, index);
    return true;
  }
  size_t at = m.address.low;
  if (at + m.dataLength > b->size || m.dataLength == 0) {
    return false;
  }
  memcpy(data(*b, index) + at, m.data, m.dataLength);
  return true;
}

int32_t SoundImage::get(const BlockDef &b, uint8_t index,
                        const ParamDef &p) const {
  return decodeValue(p, data(b, index));
}

size_t SoundImage::set(const BlockDef &b, uint8_t index, const ParamDef &p,
                       int32_t raw, uint8_t *out, uint8_t device) {
  if (raw < p.min) {
    raw = p.min;
  }
  if (raw > p.max) {
    raw = p.max;
  }
  uint8_t bytes[4];
  size_t n = valueBytes(p, raw, bytes);
  if (!n) {
    return 0;
  }
  memcpy(data(b, index) + p.offset, bytes, n);
  Address a = blockAddress(b, part_, index);
  a.low = p.offset;
  return parameterChange(out, a, bytes, n, device);
}

bool SoundImage::received(const BlockDef &b, uint8_t index) const {
  int s = slot(b, index);
  return s >= 0 && (received_ >> s) & 1;
}

int SoundImage::receivedCount() const {
  int n = 0;
  for (uint32_t r = received_; r; r &= r - 1) {
    n++;
  }
  return n;
}

int SoundImage::expectedCount() const {
  int n = 0;
  for (int i = 0; i < kNumSoundBlocks; i++) {
    if (kSoundBlocks[i].partMask & (1u << part_)) {
      n += kSoundBlocks[i].instances;
    }
  }
  return n;
}

} // namespace seqtrak
