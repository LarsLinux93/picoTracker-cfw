// microSD slot: card detection, mounting and card information.
//
// The picoTracker has no card-detect switch, so presence is polled: while no
// card is mounted, poll() retries SDIO init; while one is, it checks the card
// still answers (CMD13). File access goes through SdFat via fs():
//
//   pt::SdSlot &sd = pt::sdSlot();
//   if (sd.probe() == pt::SdSlot::MOUNTED) {
//     FsFile f;
//     f.open("/song.txt", O_RDONLY);
//   }
#pragma once
#include "SdFat.h"
#include <stddef.h>
#include <stdint.h>

namespace pt {

class SdSlot {
public:
  enum State { NO_CARD, NO_FILESYSTEM, MOUNTED };

  struct Info {
    uint8_t cardType = 0; // SD_CARD_TYPE_*
    uint32_t sectors = 0; // 512-byte sectors
    cid_t cid = {};       // maker, product name, serial, date
    uint8_t fatType = 0;  // FAT_TYPE_* (valid when MOUNTED)
    uint32_t clusterBytes = 0;

    uint64_t capacityBytes() const { return (uint64_t)sectors * 512; }
  };

  // Try to initialise the card and mount its volume now.
  State probe();
  // Call regularly (e.g. every update()). Checks at most every interval_ms.
  // Returns true if the state changed (card inserted / removed).
  bool poll(uint32_t interval_ms = 1000);
  // Unmount and stop talking to the card.
  void end();

  State state() const { return state_; }
  bool mounted() const { return state_ == MOUNTED; }
  const Info &info() const { return info_; }
  SdFs &fs() { return sd_; }

  // Free space. Scans the allocation table: can take seconds on a large
  // FAT32 card. Returns -1 if not mounted or on error.
  int64_t freeBytes();

  static const char *cardTypeName(uint8_t cardType); // "SDHC/SDXC"...
  static const char *fsTypeName(uint8_t fatType);    // "exFAT"...

private:
  SdFs sd_;
  State state_ = NO_CARD;
  Info info_;
  uint32_t nextPoll_ = 0;
};

// The board's single slot.
SdSlot &sdSlot();

// "1.2 GB", "345 MB", "12 KB", "7 B" (decimal units)
void formatSize(uint64_t bytes, char *out, size_t size);

} // namespace pt
