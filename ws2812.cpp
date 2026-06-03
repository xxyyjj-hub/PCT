#include "ws2812.h"
#include "esp32-hal-rmt.h"

#define RMT_FREQ_HZ 20000000
#define RESET_US 80

#define T0H 7
#define T0L 16
#define T1H 14
#define T1L 12

static rmt_data_t led_data[NUM_LEDS * 24];

void ws2812_init(void)
{
  rmtInit(WS2812_PIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, RMT_FREQ_HZ);
  rmtSetEOT(WS2812_PIN, 0);
}

static void grb_to_rmt(uint32_t grb, int offset)
{
  for (int i = 0; i < 24; i++) {
    if (grb & (1UL << (23 - i))) {
      led_data[offset + i].level0 = 1;
      led_data[offset + i].duration0 = T1H;
      led_data[offset + i].level1 = 0;
      led_data[offset + i].duration1 = T1L;
    } else {
      led_data[offset + i].level0 = 1;
      led_data[offset + i].duration0 = T0H;
      led_data[offset + i].level1 = 0;
      led_data[offset + i].duration1 = T0L;
    }
  }
}

void ws2812_set_pixel(uint8_t index, uint8_t r, uint8_t g, uint8_t b)
{
  if (index >= NUM_LEDS) return;
  uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;
  grb_to_rmt(grb, index * 24);
}

void ws2812_set_all(uint8_t r, uint8_t g, uint8_t b)
{
  uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;
  for (int i = 0; i < NUM_LEDS; i++) {
    grb_to_rmt(grb, i * 24);
  }
}

void ws2812_show(void)
{
  rmtWrite(WS2812_PIN, led_data, NUM_LEDS * 24, RMT_WAIT_FOR_EVER);
  delayMicroseconds(RESET_US);
}
