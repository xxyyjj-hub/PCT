#ifndef __WS2812_H
#define __WS2812_H

#include "Arduino.h"

#define WS2812_PIN 0
#define NUM_LEDS 1

void ws2812_init(void);
void ws2812_set_pixel(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b);
void ws2812_show(void);

#endif
