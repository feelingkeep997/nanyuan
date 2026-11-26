#ifndef EXIT_H
#define EXIT_H

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#define BOOT_BUTTON_GPIO GPIO_NUM_0

void EXIT_init(QueueHandle_t event_queue);

#endif
