#pragma once
#include <stddef.h>

// Writes the nearest equal-tempered note name for a frequency (A4 = 440 Hz),
// for example 220.0 -> "A3", 440.0 -> "A4", 880.0 -> "A5", 466.2 -> "A#4".
// Writes "--" if hz is below 20 Hz or the note is outside MIDI range 0..127.
// out must hold at least 5 bytes.
void pitch_note_name(float hz, char *out, size_t out_size);
