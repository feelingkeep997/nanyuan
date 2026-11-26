#include "beep.h"
#include "KEY.h"
#include "xl9555.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define KEY_NONE  (-1)    // 无按键返回值，避免与 KEY0 的 0 冲突
#define BEEP_MS   100     // 蜂鸣时长

/**
 * @brief 扫描 XL9555 上的按键
 * @retval 按键编号 0~3；无按键返回 KEY_NONE(-1)
 */
int key_scan_xl955(void)
{
    uint8_t data[2];

    if (xl9555_read_byte(data, sizeof(data)) != ESP_OK) {
        return KEY_NONE;
    }

    uint16_t pins = ((uint16_t)data[1] << 8) | data[0];

    if ((pins & KEY0_IO) == 0) return 0;
    if ((pins & KEY1_IO) == 0) return 1;
    if ((pins & KEY2_IO) == 0) return 2;
    if ((pins & KEY3_IO) == 0) return 3;
    return KEY_NONE;
}

/**
 * @brief 按键检测 + 蜂鸣器提示音
 */
void beep_key(void)
{
    int a = key_scan_xl955();

    if (a == KEY_NONE) {
        printf("no key pressed\n");
        return;                          // 没按键，直接返回，不动蜂鸣器
    }

    /* 有按键：响 → 延时 → 停 ⭐ 关键修复 */
    xl9555_pin_write(BEEP_IO, 0);        // 蜂鸣器响
    vTaskDelay(pdMS_TO_TICKS(BEEP_MS));  // 持续 100ms，人耳能听见
    xl9555_pin_write(BEEP_IO, 1);        // 停止

    switch (a) {
        case 0: printf("KEY0 pressed\n"); break;
        case 1: printf("KEY1 pressed\n"); break;
        case 2: printf("KEY2 pressed\n"); break;
        case 3: printf("KEY3 pressed\n"); break;
    }
}
