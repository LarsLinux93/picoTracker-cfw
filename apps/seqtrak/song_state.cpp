// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "song_state.h"
#include "midi_hub.h"
#include "pt/sd_slot.h"
#include "usb_device.h"
#include <stdio.h>
#include <string.h>

namespace songs {

namespace {

class UsbOutput : public song::Output {
public:
  void sysex(const uint8_t *bytes, size_t length) override {
    usb_midi_write(bytes, (uint32_t)length);
  }
  void message(const midifx::Msg &m) override {
    uint8_t b[3] = {m.status, m.data1, m.data2};
    usb_midi_write(b, 1u + m.dataBytes());
  }
};

song::Song theSong;
UsbOutput output;
song::Engine theEngine(theSong, output);

class EngineClock : public hub::Clocked {
public:
  void clock() override { theEngine.clock(); }
  void start() override { theEngine.start(); }
  void stop() override { theEngine.stop(); }
};
EngineClock engineClock;

void path(int file, char *out, size_t size) {
  snprintf(out, size, "/seqtrak/songs/song%02d.txt", file);
}

bool ready(char *error, size_t size) {
  pt::SdSlot &sd = pt::sdSlot();
  if (!sd.mounted() && sd.probe() != pt::SdSlot::MOUNTED) {
    snprintf(error, size, "no SD card");
    return false;
  }
  return true;
}

void writeLine(void *ctx, const char *line) {
  FsFile *f = static_cast<FsFile *>(ctx);
  f->write(line, strlen(line));
  f->write("\n", 1);
}

} // namespace

void init() {
  theSong.init();
  hub::addClocked(&engineClock);
}

song::Song &song() { return theSong; }
song::Engine &engine() { return theEngine; }

bool save(int file, char *error, size_t size) {
  if (!ready(error, size)) return false;
  SdFs &fs = pt::sdSlot().fs();
  if (!fs.exists("/seqtrak/songs") && !fs.mkdir("/seqtrak/songs", true)) {
    snprintf(error, size, "can't make /seqtrak/songs");
    return false;
  }
  char p[40];
  path(file, p, sizeof(p));
  FsFile f;
  if (!f.open(p, O_WRONLY | O_CREAT | O_TRUNC)) {
    snprintf(error, size, "can't write song%02d", file);
    return false;
  }
  theSong.write(writeLine, &f);
  bool ok = f.close();
  if (!ok) snprintf(error, size, "write failed");
  return ok;
}

bool load(int file, char *error, size_t size) {
  if (!ready(error, size)) return false;
  char p[40];
  path(file, p, sizeof(p));
  FsFile f;
  if (!f.open(p, O_RDONLY)) {
    snprintf(error, size, "no song%02d", file);
    return false;
  }
  theEngine.stop();
  theSong.init();
  char line[200];
  int bad = 0, n;
  while ((n = f.fgets(line, sizeof(line))) > 0) {
    bad += !theSong.parseLine(line);
  }
  f.close();
  if (bad) {
    snprintf(error, size, "%d line(s) skipped", bad);
  }
  return true;
}

} // namespace songs
