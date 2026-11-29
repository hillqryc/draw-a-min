#include "pico/stdlib.h"
#include "audio/audio.h"

int main(void) {
    /*testing pwm stuff*/
    audio_init(15);
    float notes[] = {261.63f, 293.66f, 329.63f, 349.23f,
                     392.00f, 440.00f, 493.88f, 523.25f};
    while (true) {
        for (int i = 0; i < 8; i++) {
            audio_set_frequency(notes[i]);
            audio_play();
            sleep_ms(250);
            audio_stop();
            sleep_ms(80);
        }
        sleep_ms(1000);
    }
}