/*
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 2024 xiphonics, inc. (original input.cpp)
 */
#include "input.h"
#include "board/gpio.h"
#include "hardware/gpio.h"

// Buttons sit on GP8..GP16 in KEYPAD_BITS order and are active low.
_Static_assert(INPUT_LEFT == 8 && INPUT_PLAY == 16,
               "scanKeys() assumes buttons on GP8..GP16");

uint16_t scanKeys() { return (~gpio_get_all() & 0x0001FF00) >> 8; }
