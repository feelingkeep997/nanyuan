#ifndef BEEP_H
#define BEEP_H

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "xl9555.h"

int key_scan_xl955(void);
void beep_key(void);

#endif
