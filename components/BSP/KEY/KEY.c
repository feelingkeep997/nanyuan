#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "KEY.h"

void key_init(void)
{
        gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
        gpio_config(&cfg);
}
int KEY_Scan(void)
{
  if(gpio_get_level(KEY0_IO)==1) {return  0;}
  if(gpio_get_level(KEY1_IO)==1) {return  1;}
  if(gpio_get_level(KEY2_IO)==1) {return  2;}
  if(gpio_get_level(KEY3_IO)==1) {return  3;}
  return  4;
}