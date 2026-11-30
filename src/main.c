#include "pico/stdlib.h"
#include "audio/audio.h"

int main(void) {
    /*testing pwm stuff*/
    audio_init(15);
    audio_set_volume(0.10f);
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
    while (true) {
        for (int i = 0; i < count; i++) {
            audio_set_frequency(notes[i]);
            audio_play();
            sleep_ms(250);
            audio_stop();
            sleep_ms(80);
        }
        sleep_ms(1000);
    }
}