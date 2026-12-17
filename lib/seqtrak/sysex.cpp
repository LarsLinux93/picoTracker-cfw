// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "seqtrak/sysex.h"

namespace seqtrak {

namespace {

size_t header(uint8_t *out, uint8_t kind, uint8_t device) {
  out[0] = 0xF0;
  out[1] = YAMAHA_ID;
  out[2] = (uint8_t)(kind | (device & 0x0F));
  out[3] = GROUP_HIGH;
  out[4] = GROUP_LOW;
  return 5;
}

size_t addressed(uint8_t *out, uint8_t kind, Address a, uint8_t device) {
  size_t n = header(out, kind, device);
  out[n++] = MODEL_ID;
  out[n++] = a.high;
  out[n++] = a.mid;
  out[n++] = a.low;
  return n;
}

} // namespace

size_t identityRequest(uint8_t *out) {
  static const uint8_t msg[] = {0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7};
  for (size_t i = 0; i < sizeof(msg); i++) {
    out[i] = msg[i];
  }
  return sizeof(msg);
}

size_t parameterChange(uint8_t *out, Address a, const uint8_t *data,
                       size_t count, uint8_t device) {
  size_t n = addressed(out, 0x10, a, device);
  for (size_t i = 0; i < count; i++) {
    out[n++] = data[i] & 0x7F;
  }
  out[n++] = 0xF7;
  return n;
}

size_t dumpRequest(uint8_t *out, Address a, uint8_t device) {
  size_t n = addressed(out, 0x20, a, device);
  out[n++] = 0xF7;
  return n;
}

size_t parameterRequest(uint8_t *out, Address a, uint8_t device) {
  size_t n = addressed(out, 0x30, a, device);
  out[n++] = 0xF7;
  return n;
}

size_t bulkDump(uint8_t *out, Address a, const uint8_t *data, size_t count,
                uint8_t device) {
  if (count + 13 > MAX_MESSAGE) {
    return 0;
  }
  size_t n = header(out, 0x00, device);
  size_t byteCount = count + 4; // model + 3 address bytes + data
  out[n++] = (uint8_t)((byteCount >> 7) & 0x7F);
  out[n++] = (uint8_t)(byteCount & 0x7F);
  size_t sumStart = n; // checksum covers model, address and data
  out[n++] = MODEL_ID;
  out[n++] = a.high;
  out[n++] = a.mid;
  out[n++] = a.low;
  for (size_t i = 0; i < count; i++) {
    out[n++] = data[i] & 0x7F;
  }
  out[n] = checksum(out + sumStart, n - sumStart);
  n++;
  out[n++] = 0xF7;
  return n;
}

uint8_t checksum(const uint8_t *bytes, size_t count) {
  uint32_t sum = 0;
  for (size_t i = 0; i < count; i++) {
    sum += bytes[i];
  }
  return (uint8_t)((128 - (sum & 0x7F)) & 0x7F);
}

Message parse(const uint8_t *m, size_t len) {
  Message r;
  if (len < 6 || m[0] != 0xF0 || m[len - 1] != 0xF7) {
    return r;
  }

  // Identity reply: F0 7E 7F 06 02 43 00 41 64 06 mm 00 00 7F F7
  if (m[1] == 0x7E && m[3] == 0x06 && m[4] == 0x02) {
    r.kind = Kind::Identity;
    r.isSeqtrak = len >= 12 && m[5] == YAMAHA_ID && m[8] == 0x64 &&
                  m[9] == 0x06;
    r.version = len >= 12 ? m[10] : 0;
    return r;
  }

  r.kind = Kind::Other;
  if (m[1] != YAMAHA_ID || m[3] != GROUP_HIGH || m[4] != GROUP_LOW) {
    return r;
  }
  uint8_t kind = m[2] & 0xF0;
  r.device = m[2] & 0x0F;

  if (kind == 0x00) {
    // F0 43 0n 7F 1C bh bl 0C ah am al dd.. cc F7
    if (len < 13 || m[7] != MODEL_ID) {
      return r;
    }
    r.kind = Kind::Bulk;
    r.address = {m[8], m[9], m[10]};
    r.data = m + 11;
    r.dataLength = len - 13;
    // Valid when model + address + data + cc adds up to a multiple of 128
    uint32_t sum = 0;
    for (size_t i = 7; i < len - 1; i++) {
      sum += m[i];
    }
    r.checksumOk = (sum & 0x7F) == 0;
    return r;
  }

  // F0 43 kn 7F 1C 0C ah am al [dd..] F7
  if (len < 10 || m[5] != MODEL_ID) {
    return r;
  }
  r.address = {m[6], m[7], m[8]};
  r.data = m + 9;
  r.dataLength = len - 10;
  if (kind == 0x10) {
    r.kind = Kind::Parameter;
  } else if (kind == 0x20) {
    r.kind = Kind::DumpRequest;
  } else if (kind == 0x30) {
    r.kind = Kind::ParameterRequest;
  }
  return r;
}

size_t unpack7(const uint8_t *in, size_t count, uint8_t *out, size_t max) {
  size_t n = 0;
  for (size_t g = 0; g < count; g += 8) {
    uint8_t msbs = in[g];
    for (size_t i = 0; i < 7 && g + 1 + i < count && n < max; i++) {
      out[n++] = (uint8_t)((in[g + 1 + i] & 0x7F) | (((msbs >> i) & 1) << 7));
    }
  }
  return n;
}

void decodeName(const uint8_t *field, size_t count, char *out, size_t size) {
  if (size == 0) {
    return;
  }
  uint8_t raw[MAX_MESSAGE];
  size_t n = unpack7(field, count, raw, sizeof(raw));
  size_t o = 0;
  for (size_t i = 0; i < n && raw[i] != 0 && o + 1 < size; i++) {
    out[o++] = (raw[i] >= 0x20 && raw[i] < 0x7F) ? (char)raw[i] : '?';
  }
  while (o > 0 && out[o - 1] == ' ') {
    o--;
  }
  out[o] = 0;
}

bool Assembler::feed(uint8_t b) {
  if (b >= 0xF8) {
    return false; // realtime: may appear anywhere, never part of the message
  }
  if (b == 0xF0) {
    active_ = true;
    overflow_ = false;
    len_ = 0;
  } else if (!active_) {
    return false;
  } else if (b & 0x80 && b != 0xF7) {
    active_ = false; // another status byte: unterminated SysEx, drop it
    return false;
  }
  if (len_ < MAX_MESSAGE) {
    buf_[len_++] = b;
  } else {
    overflow_ = true;
  }
  if (b == 0xF7) {
    active_ = false;
    if (overflow_) {
      buf_[MAX_MESSAGE - 1] = 0xF7; // keep it framed; caller checks overflowed()
    }
    return true;
  }
  return false;
}

} // namespace seqtrak
