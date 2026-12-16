#include "pt/sd_slot.h"
#include "board/platform.h"
#include "sd_sdio_config.h"
#include <stdio.h>

namespace pt {

SdSlot &sdSlot() {
  static SdSlot slot;
  return slot;
}

SdSlot::State SdSlot::probe() {
  nextPoll_ = millis() + 1000;
  info_ = Info();
  if (!sd_.cardBegin(SD_CONFIG)) {
    state_ = NO_CARD;
    return state_;
  }
  info_.cardType = sd_.card()->type();
  info_.sectors = sd_.card()->sectorCount();
  sd_.card()->readCID(&info_.cid);
  if (!sd_.volumeBegin()) {
    printf("SD: card found, no filesystem\n");
    state_ = NO_FILESYSTEM;
    return state_;
  }
  info_.fatType = sd_.fatType();
  info_.clusterBytes = sd_.bytesPerCluster();
  printf("SD: mounted %s %s\n", cardTypeName(info_.cardType),
         fsTypeName(info_.fatType));
  state_ = MOUNTED;
  return state_;
}

bool SdSlot::poll(uint32_t interval_ms) {
  uint32_t now = millis();
  if ((int32_t)(now - nextPoll_) < 0) {
    return false;
  }
  nextPoll_ = now + interval_ms;
  State before = state_;
  if (state_ == NO_CARD) {
    probe();
    nextPoll_ = millis() + interval_ms;
  } else if (sd_.card()->status() == 0) { // card stopped answering
    printf("SD: card removed\n");
    end();
  }
  return state_ != before;
}

void SdSlot::end() {
  sd_.end();
  state_ = NO_CARD;
  info_ = Info();
}

int64_t SdSlot::freeBytes() {
  if (state_ != MOUNTED) {
    return -1;
  }
  int32_t clusters = sd_.freeClusterCount();
  return clusters < 0 ? -1 : (int64_t)clusters * info_.clusterBytes;
}

const char *SdSlot::cardTypeName(uint8_t t) {
  switch (t) {
  case SD_CARD_TYPE_SD1: return "SD (v1)";
  case SD_CARD_TYPE_SD2: return "SD (v2)";
  case SD_CARD_TYPE_SDHC: return "SDHC/SDXC";
  default: return "unknown";
  }
}

const char *SdSlot::fsTypeName(uint8_t t) {
  switch (t) {
  case FAT_TYPE_FAT12: return "FAT12";
  case FAT_TYPE_FAT16: return "FAT16";
  case FAT_TYPE_FAT32: return "FAT32";
  case FAT_TYPE_EXFAT: return "exFAT";
  default: return "none";
  }
}

void formatSize(uint64_t bytes, char *out, size_t size) {
  if (bytes >= 1000000000ull) {
    uint32_t t = (uint32_t)(bytes / 100000000ull) % 100000u;
    snprintf(out, size, "%lu.%lu GB", (unsigned long)(t / 10),
             (unsigned long)(t % 10));
  } else if (bytes >= 1000000ull) {
    snprintf(out, size, "%lu MB", (unsigned long)(bytes / 1000000ull));
  } else if (bytes >= 1000ull) {
    snprintf(out, size, "%lu KB", (unsigned long)(bytes / 1000ull));
  } else {
    snprintf(out, size, "%lu B", (unsigned long)bytes);
  }
}

} // namespace pt
