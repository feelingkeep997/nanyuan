#include "beep.h"

#define KEY_NONE (-1)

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

void beep_on(void)
{
    xl9555_pin_write(BEEP_IO, 1);
}

void beep_off(void)
{
    xl9555_pin_write(BEEP_IO, 0);
}
