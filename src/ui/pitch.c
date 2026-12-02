#include "pitch.h"
#include <math.h>
#include <stdio.h>

static const char *const k_names[12] = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};


void pitch_note_name(float hz, char *out, size_t out_size) {
    if (out == NULL || out_size == 0) return;

    if (!(hz >= 20.0f)) {
        snprintf(out, out_size, "--");
        return;
    }

    int midi = (int)lroundf(12.0f * log2f(hz / 440.0f)) + 69;

    if (midi < 0 || midi > 127) {
        snprintf(out, out_size, "--");
        return;
    }

    snprintf(out, out_size, "%s%d", k_names[midi % 12], midi / 12 - 1);
}

