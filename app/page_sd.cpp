// SD card: detection and information.
// The board has no card-detect switch, so presence is polled: while no card
// is found the page retries SDIO init every second; while a card is mounted
// it checks the card still answers (CMD13).
//   ENTER  count free space (can take a few seconds on large FAT32 cards)
//   EDIT   re-read the card
#include "SdFat.h"
#include "board/platform.h"
#include "page.h"
#include "sd_sdio_config.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>

namespace {

SdFs sd;

enum State { NO_CARD, NO_FS, MOUNTED };

const int kMaxEntries = 9;
struct Entry {
  char name[24];
  bool dir;
  uint64_t size;
};

const char *card_type(uint8_t t) {
  switch (t) {
  case SD_CARD_TYPE_SD1: return "SD (v1)";
  case SD_CARD_TYPE_SD2: return "SD (v2)";
  case SD_CARD_TYPE_SDHC: return "SDHC/SDXC";
  default: return "unknown";
  }
}

const char *fs_type(uint8_t t) {
  switch (t) {
  case FAT_TYPE_FAT12: return "FAT12";
  case FAT_TYPE_FAT16: return "FAT16";
  case FAT_TYPE_FAT32: return "FAT32";
  case FAT_TYPE_EXFAT: return "exFAT";
  default: return "none";
  }
}

// "1.2 GB", "345 MB", "12 KB"
void fmt_size(uint64_t bytes, char *out, size_t sz) {
  if (bytes >= 1000000000ull) {
    uint32_t t = (uint32_t)(bytes / 100000000ull) % 100000u; // < 10 PB
    snprintf(out, sz, "%lu.%lu GB", (unsigned long)(t / 10),
             (unsigned long)(t % 10));
  } else if (bytes >= 1000000ull) {
    snprintf(out, sz, "%lu MB", (unsigned long)(bytes / 1000000ull));
  } else if (bytes >= 1000ull) {
    snprintf(out, sz, "%lu KB", (unsigned long)(bytes / 1000ull));
  } else {
    snprintf(out, sz, "%lu B", (unsigned long)bytes);
  }
}

class SdPage : public Page {
public:
  const char *title() const override { return "SD Card"; }

  void enter() override {
    state_ = NO_CARD;
    probe();
  }

  void exit() override {
    sd.end();
    state_ = NO_CARD;
  }

  void update(const Keys &k) override {
    uint32_t now = millis();
    if (k.hit(KEY_EDIT)) {
      probe();
    } else if (k.hit(KEY_ENTER) && state_ == MOUNTED && free_ < 0) {
      countFree();
    } else if ((int32_t)(now - next_poll_) >= 0) {
      if (state_ == NO_CARD) {
        probe();
      } else if (sd.card()->status() == 0) { // card stopped answering
        printf("SD: card removed\n");
        sd.end();
        state_ = NO_CARD;
      }
      next_poll_ = millis() + 1000;
    }
  }

  void draw() override {
    int y = ui::ROW_FIRST;
    if (state_ == NO_CARD) {
      static const char spin[] = "|/-\\";
      ui::row(y, ui::BG, ui::WARN, " NO CARD DETECTED");
      ui::row(y + 2, ui::TEXT, ui::BG, " Insert a microSD card.");
      ui::row(y + 3, ui::DIM, ui::BG, " Checking every second... %c",
              spin[(millis() / 250) % 4]);
      ui::row(y + 5, ui::FAINT, ui::BG, " FAT16, FAT32 and exFAT cards");
      ui::row(y + 6, ui::FAINT, ui::BG, " are supported.");
      for (int r = y + 7; r <= ui::ROW_LAST; r++) {
        ui::row(r, ui::TEXT, ui::BG, "%s", "");
      }
      ui::footer(" EDIT retry now");
      return;
    }

    char cap[16];
    fmt_size((uint64_t)sectors_ * 512, cap, sizeof(cap));
    ui::row(y, ui::BG, state_ == MOUNTED ? ui::OK : ui::WARN,
            state_ == MOUNTED ? " CARD MOUNTED" : " CARD FOUND - NO FILESYSTEM");
    y += 2;
    ui::row(y++, ui::TEXT, ui::BG, " Type     %s  %s", card_type(type_), cap);
    ui::row(y++, ui::TEXT, ui::BG, " Maker    %02X %c%c  %.5s rev %d.%d",
            cid_.mid, cid_.oid[0] ? cid_.oid[0] : ' ',
            cid_.oid[1] ? cid_.oid[1] : ' ', cid_.pnm, cid_.prvN(),
            cid_.prvM());
    ui::row(y++, ui::TEXT, ui::BG, " Serial   %08lX  made %d-%02d",
            (unsigned long)cid_.psn(), cid_.mdtYear(), cid_.mdtMonth());

    if (state_ == MOUNTED) {
      char clus[16];
      fmt_size(cluster_bytes_, clus, sizeof(clus));
      ui::row(y++, ui::TEXT, ui::BG, " Format   %s, %s clusters",
              fs_type(fat_type_), clus);
      if (free_ >= 0) {
        char fr[16];
        fmt_size((uint64_t)free_ * cluster_bytes_, fr, sizeof(fr));
        ui::row(y++, ui::TEXT, ui::BG, " Free     %s", fr);
      } else {
        ui::row(y++, ui::DIM, ui::BG, " Free     ENTER to count");
      }
      y++;
      ui::row(y++, ui::DIM, ui::BG, " Root: %d entr%s", total_entries_,
              total_entries_ == 1 ? "y" : "ies");
      for (int i = 0; i < kMaxEntries && y <= ui::ROW_LAST; i++, y++) {
        if (i < shown_entries_) {
          const Entry &e = entries_[i];
          char sz[16] = "";
          if (!e.dir) {
            fmt_size(e.size, sz, sizeof(sz));
          }
          ui::row(y, e.dir ? ui::INFO : ui::TEXT, ui::BG, "  %s%-20.20s %s",
                  e.dir ? "/" : " ", e.name, e.dir ? "" : sz);
        } else if (i == shown_entries_ && total_entries_ > shown_entries_) {
          ui::row(y, ui::FAINT, ui::BG, "  ... %d more",
                  total_entries_ - shown_entries_);
        } else {
          ui::row(y, ui::TEXT, ui::BG, "%s", "");
        }
      }
    } else {
      ui::row(y++, ui::WARN, ui::BG, " No FAT/exFAT volume found.");
      ui::row(y++, ui::DIM, ui::BG, " Format the card on a computer.");
    }
    for (; y <= ui::ROW_LAST; y++) {
      ui::row(y, ui::TEXT, ui::BG, "%s", "");
    }
    ui::footer(state_ == MOUNTED && free_ < 0 ? " ENTER free space  EDIT reload"
                                              : " EDIT reload");
  }

private:
  void probe() {
    next_poll_ = millis() + 1000;
    free_ = -1;
    shown_entries_ = total_entries_ = 0;
    if (!sd.cardBegin(SD_CONFIG)) {
      state_ = NO_CARD;
      return;
    }
    type_ = sd.card()->type();
    sectors_ = sd.card()->sectorCount();
    sd.card()->readCID(&cid_);
    if (!sd.volumeBegin()) {
      state_ = NO_FS;
      printf("SD: card found, no filesystem\n");
      return;
    }
    state_ = MOUNTED;
    fat_type_ = sd.fatType();
    cluster_bytes_ = sd.bytesPerCluster();
    printf("SD: mounted %s %s\n", card_type(type_), fs_type(fat_type_));
    listRoot();
  }

  void listRoot() {
    FsFile root, f;
    if (!root.open("/")) {
      return;
    }
    while (f.openNext(&root, O_RDONLY)) {
      if (!f.isHidden()) {
        if (shown_entries_ < kMaxEntries) {
          Entry &e = entries_[shown_entries_++];
          f.getName(e.name, sizeof(e.name));
          e.dir = f.isDir();
          e.size = f.fileSize();
        }
        total_entries_++;
      }
      f.close();
    }
    root.close();
  }

  void countFree() {
    ui::row(ui::ROW_FIRST + 7, ui::WARN, ui::BG, " Free     counting...");
    ui::flush();
    free_ = sd.freeClusterCount();
  }

  State state_ = NO_CARD;
  uint8_t type_ = 0, fat_type_ = 0;
  uint32_t sectors_ = 0, cluster_bytes_ = 0;
  cid_t cid_ = {};
  int32_t free_ = -1;
  Entry entries_[kMaxEntries];
  int shown_entries_ = 0, total_entries_ = 0;
  uint32_t next_poll_ = 0;
};

SdPage instance;
} // namespace

Page &sdPage = instance;
