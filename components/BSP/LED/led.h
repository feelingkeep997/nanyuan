#ifndef LED_H
#define LED_H

#include "driver/gpio.h"

#define LED_GPIO GPIO_NUM_1

void led_init(void);
void led_on(void);
void led_off(void);
void led_on_flash();

#endif
