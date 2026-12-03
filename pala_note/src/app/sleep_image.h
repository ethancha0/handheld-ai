#pragma once

// Folder on the SD card holding the deep-sleep pictures (.png/.jpg/.jpeg).
#define SLEEP_IMAGE_DIR "/sleep"

// Picks a random picture from SLEEP_IMAGE_DIR (avoiding the previous pick when
// there is more than one), scales it to fit the box without enlarging it, and
// draws it in black/white with dithering. Returns false if no picture could
// be drawn; the caller then shows a plain fallback.
bool drawRandomSleepImage(int boxX, int boxY, int boxW, int boxH);
