// Copyright 2026 the picoTracker SEQTRAK firmware authors.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The song in memory, its engine (driven by the hub's transport) and song
// files on the SD card: /seqtrak/songs/song01.txt .. song16.txt.
#pragma once
#include "song/song.h"
#include <stddef.h>

namespace songs {

void init(); // once, after hub::init()
song::Song &song();
song::Engine &engine();

static const int kFiles = 16;
// Save or load file 1..16. On failure, `error` says why.
bool save(int file, char *error, size_t size);
bool load(int file, char *error, size_t size);

} // namespace songs
