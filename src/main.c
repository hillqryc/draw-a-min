#include "pico/stdlib.h"
#include "audio/audio.h"
#include <math.h>
#include <stdio.h>

int main(void) {
    stdio_init_all(); 


    /*---- testing pwm stuff ---- */

    /*audio_init(15);
    audio_set_volume(0.10f);
    
    static int16_t sine[AUDIO_TABLE_LEN], square[AUDIO_TABLE_LEN], saw[AUDIO_TABLE_LEN];
    for (int i = 0; i < AUDIO_TABLE_LEN; i++) {
        sine[i]   = (int16_t)(32767.0f * sinf(2.0f * 3.14159265f * i / AUDIO_TABLE_LEN));
        square[i] = (i < 128) ? 20000 : -20000;
        saw[i]    = (int16_t)(-32767 + i * 256);
    }
    const int16_t *shapes[] = {sine, square, saw};
    int s = 0;

    // "Twinkle Twinkle Little Star" (C4 = 261.63 Hz)
    float notes[] = {
        261.63f, 261.63f, 392.00f, 392.00f, 440.00f, 440.00f, 392.00f,  // C C G G A A G
        349.23f, 349.23f, 329.63f, 329.63f, 293.66f, 293.66f, 261.63f,  // F F E E D D C
        392.00f, 392.00f, 349.23f, 349.23f, 329.63f, 329.63f, 293.66f,  // G G F F E E D
        392.00f, 392.00f, 349.23f, 349.23f, 329.63f, 329.63f, 293.66f,  // G G F F E E D
        261.63f, 261.63f, 392.00f, 392.00f, 440.00f, 440.00f, 392.00f,  // C C G G A A G
        349.23f, 349.23f, 329.63f, 329.63f, 293.66f, 293.66f, 261.63f   // F F E E D D C
    };
    int count = sizeof(notes) / sizeof(notes[0]);
    const char *names[] = {"sine", "square", "saw"};
    while (true) {
        audio_set_wavetable(shapes[s], AUDIO_TABLE_LEN, s);
        s = (s + 1) % 3;

        for (int i = 0; i < count; i++) {
            audio_set_frequency(notes[i]);
            audio_play();

            sleep_ms(5);
            printf("%.2f Hz; shape=%s\n",
                   audio_get_frequency(),
                   names[audio_get_wavetable_id()]);
            /*printf("%.2f Hz; shape=%s; playing=%d; maxtick=%lu us\n",
                   audio_get_frequency(),
                   names[audio_get_wavetable_id()],
                   audio_is_playing(),
                   (unsigned long)audio_get_max_tick_us());
            audio_reset_max_tick_us();

            absolute_time_t end = make_timeout_time_ms(360);
            volatile float junk = 0;
            int k = 0;
            while (!time_reached(end)) {
                junk += sinf(k++);
            }
            sleep_ms(40);
        }
        sleep_ms(1500);
    }*/
}