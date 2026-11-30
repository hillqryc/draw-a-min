#ifndef TOUCH_H
#define TOUCH_H 

#include <stdint.h>

int touch_write(uint8_t reg, uint8_t data);
int touch_read(uint8_t reg, uint8_t data[], uint8_t len);

int init_touch(void);
int read_touch(void);
int rotate_touch(uint8_t rotation);

uint16_t touch_get_x(void);
uint16_t touch_get_y(void);

#endif