#ifndef KEY_H
#define KEY_H

#include "driver/gpio.h"
#include "stdio.h"
#include "freertos/FreeRTOS.h"
#include "xl9555.h"
#define KEY_GPIO GPIO_NUM_27

void key_init(void);
int KEY_Scan(void);
#endif
