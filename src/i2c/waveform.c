#include "waveform.h"
#include "../audio/audio.h"

#define MAX_AMPLITUDE 32767

//store wave samples
static int16_t values[AUDIO_TABLE_LEN] = {0};

//track which samples have drawing points
static uint8_t filled[AUDIO_TABLE_LEN] = {0};

//store completed waveform
static int16_t samples[AUDIO_TABLE_LEN] = {0};

static int valid_count = 0;
static int waveform_rdy = 0;

void clear_waveform(void){
    //reset arrays
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        values[i] = 0;
        filled[i] = 0;
        samples[i] = 0;
    }

    valid_count = 0;
    waveform_rdy = 0;
}

int add_waveform_point(uint16_t x, uint16_t y, uint16_t width, uint16_t height){
    if (width < 2 || height < 2){
        return -1;
    }

    if (x >= width || y >= height){
        return -1;
    }

    int index = ((uint32_t)x * AUDIO_TABLE_LEN) / width;

    //map y coord to normalized amplitude
    float amplitude = 1.0f - (2.0f * y) / (height - 1);

    //convert amplitude to signed 16 bit sample
    values[index] = (int16_t)(amplitude * MAX_AMPLITUDE);

    //count unique sample positions
    if (filled[index] == 0){
        valid_count++;
    }

    //mark sample position as filled
    filled[index] = 1;

    //regenerate waveform after new point
    waveform_rdy = 0;

    return 0;
}

int generate_waveform(void){

    //check for sufficient drawing points
    if (valid_count < 2){
        return -1;
    }

    //copy original drawing samples
    for (int i = 0; i < AUDIO_TABLE_LEN; i++){
        samples[i] = values[i];
    }

    //find first filled sample
    int first = 0; 

    while (filled[first] == 0){
        first ++;
    }

    int left = first;

    //estimate btwn known sample positions
    for (int right = first + 1; right < AUDIO_TABLE_LEN; right++){
        if (filled[right] == 1){
            for (int i = left + 1; i < right; i++){
                float fraction = (float)(i - left) / (right - left);

                samples[i] = (int16_t)(values[left] + fraction * (values[right] - values[left])); 
            }

            left = right;
        }
    }

    int last = left; //last filled sample

    //gap across waveform boundary
    int gap = AUDIO_TABLE_LEN - last + first;

    //estimate btwn last and first samples
    for (int i = 1; i < gap; i++){
        int index = (last + i) % AUDIO_TABLE_LEN;

        float fraction = (float)i / gap;

        samples[index] = (int16_t)(values[last] + fraction * (values[first] - values[last]));
    }

    waveform_rdy = 1;

    return 0;
}

int16_t waveform_get_sample(int index){
    if (index < 0 || index >= AUDIO_TABLE_LEN || waveform_rdy == 0){
        return 0;
    }

    return samples[index];
}

int send_waveform(uint8_t id){
    //check if waveform generated
    if (waveform_rdy == 0){
        return -1;
    }

    if (audio_set_wavetable(samples, AUDIO_TABLE_LEN, id)){
        return 0;
    }

    return -1;
}