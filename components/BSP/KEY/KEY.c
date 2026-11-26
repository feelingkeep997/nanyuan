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
int KEY_Scan(void) {
  static int last_key_state = 0;
  int key_state = 0;

  if (gpio_get_level(KEY_GPIO) == 0) {
    vTaskDelay(pdMS_TO_TICKS(20));
    key_state = (gpio_get_level(KEY_GPIO) == 0);
  }

  if (key_state && !last_key_state) {
    printf("第十八组：陈闻辉，卓建森\n");
  }
  last_key_state = key_state;
  return key_state;//按下返回1
}