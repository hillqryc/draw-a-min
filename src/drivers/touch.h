#pragma once

#include <stdbool.h>

bool touch_init(void);
bool touch_read(bool *down, int *x, int *y);
