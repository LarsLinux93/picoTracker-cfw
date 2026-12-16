// SD card: detection and information (detection/mounting is pt::SdSlot).
//   ENTER  count free space (can take a few seconds on large FAT32 cards)
//   EDIT   re-read the card
#include "board/platform.h"
#include "pages.h"
#include "pt/sd_slot.h"
#include "pt/ui.h"
#include <stdio.h>

using namespace pt;

namespace {

const int kMaxEntries = 9;
struct Entry {
  char name[24];
  bool dir;
  uint64_t size;
};

class SdPage : public Page {
public:
  const char *title() const override { return "SD Card"; }

  void enter() override {
    sdSlot().probe();
    refresh();
  }

  void exit() override { sdSlot().end(); }

  void update(const Keys &k) override {
    SdSlot &sd = sdSlot();
    if (k.hit(KEY_EDIT)) {
      sd.probe();
      refresh();
    } else if (k.hit(KEY_ENTER) && sd.mounted() && free_ < 0) {
      ui::row(ui::ROW_FIRST + 7, ui::WARN, ui::BG, " Free     counting...");
      ui::flush();
      free_ = sd.freeBytes();
    } else if (sd.poll()) {
      refresh(); // inserted or removed
    }
  }

  void draw() override {
    SdSlot &sd = sdSlot();
    int y = ui::ROW_FIRST;
    if (sd.state() == SdSlot::NO_CARD) {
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

    const SdSlot::Info &info = sd.info();
    char cap[16];
    formatSize(info.capacityBytes(), cap, sizeof(cap));
    ui::row(y, ui::BG, sd.mounted() ? ui::OK : ui::WARN,
            sd.mounted() ? " CARD MOUNTED" : " CARD FOUND - NO FILESYSTEM");
    y += 2;
    ui::row(y++, ui::TEXT, ui::BG, " Type     %s  %s",
            SdSlot::cardTypeName(info.cardType), cap);
    const cid_t &cid = info.cid;
    ui::row(y++, ui::TEXT, ui::BG, " Maker    %02X %c%c  %.5s rev %d.%d",
            cid.mid, cid.oid[0] ? cid.oid[0] : ' ', cid.oid[1] ? cid.oid[1] : ' ',
            cid.pnm, cid.prvN(), cid.prvM());
    ui::row(y++, ui::TEXT, ui::BG, " Serial   %08lX  made %d-%02d",
            (unsigned long)cid.psn(), cid.mdtYear(), cid.mdtMonth());

    if (sd.mounted()) {
      char clus[16];
      formatSize(info.clusterBytes, clus, sizeof(clus));
      ui::row(y++, ui::TEXT, ui::BG, " Format   %s, %s clusters",
              SdSlot::fsTypeName(info.fatType), clus);
      if (free_ >= 0) {
        char fr[16];
        formatSize((uint64_t)free_, fr, sizeof(fr));
        ui::row(y++, ui::TEXT, ui::BG, " Free     %s", fr);
      } else {
        ui::row(y++, ui::DIM, ui::BG, " Free     ENTER to count");
      }
      y++;
      ui::row(y++, ui::DIM, ui::BG, " Root: %d entr%s", total_,
              total_ == 1 ? "y" : "ies");
      for (int i = 0; i < kMaxEntries && y <= ui::ROW_LAST; i++, y++) {
        if (i < shown_) {
          const Entry &e = entries_[i];
          char sz[16] = "";
          if (!e.dir) {
            formatSize(e.size, sz, sizeof(sz));
          }
          ui::row(y, e.dir ? ui::INFO : ui::TEXT, ui::BG, "  %s%-20.20s %s",
                  e.dir ? "/" : " ", e.name, sz);
        } else if (i == shown_ && total_ > shown_) {
          ui::row(y, ui::FAINT, ui::BG, "  ... %d more", total_ - shown_);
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
    ui::footer(sd.mounted() && free_ < 0 ? " ENTER free space  EDIT reload"
                                         : " EDIT reload");
  }

private:
  // Re-read what is shown after the card state changed
  void refresh() {
    free_ = -1;
    shown_ = total_ = 0;
    if (!sdSlot().mounted()) {
      return;
    }
    FsFile root, f;
    if (!root.open("/")) {
      return;
    }
    while (f.openNext(&root, O_RDONLY)) {
      if (!f.isHidden()) {
        if (shown_ < kMaxEntries) {
          Entry &e = entries_[shown_++];
          f.getName(e.name, sizeof(e.name));
          e.dir = f.isDir();
          e.size = f.fileSize();
        }
        total_++;
      }
      f.close();
    }
    root.close();
  }

  int64_t free_ = -1;
  Entry entries_[kMaxEntries];
  int shown_ = 0, total_ = 0;
};

SdPage instance;
} // namespace

Page &sdPage = instance;
