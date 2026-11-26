#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "exit.h"
#include "led.h"
#include "uart.h"
#include "beep.h"
#include "xl9555.h"

#define KEY_NONE -1
#define KEY_DEBOUNCE_COUNT 2
#define BOOT_DEBOUNCE_MS 200
#define ALARM_HALF_PERIOD_MS 200

typedef enum {
    MODE_BASIC = 0,
    MODE_ALARM,
    MODE_COUNT,
    MODE_MAX
} work_mode_t;

typedef struct {
    uint8_t beep_on;
    uint16_t duration_ms;
} sos_step_t;

static const sos_step_t sos_pattern[] = {
    {1, 200}, {0, 200}, {1, 200}, {0, 200}, {1, 200}, {0, 200},
    {1, 600}, {0, 200}, {1, 600}, {0, 200}, {1, 600}, {0, 200},
    {1, 200}, {0, 200}, {1, 200}, {0, 200}, {1, 200}, {0, 200},
    {0, 1000}
};

static work_mode_t current_mode = MODE_BASIC;
static int32_t key_counter;
static bool alarm_active;
static bool sos_active;
static bool alarm_level;
static size_t sos_step;
static TickType_t alarm_tick;
static TickType_t sos_tick;

static int key_scan_event(void)
{
    static int candidate = KEY_NONE;
    static int stable_key = KEY_NONE;
    static uint8_t stable_count;
    int raw_key = key_scan_xl955();

    if (raw_key != candidate) {
        candidate = raw_key;
        stable_count = 1;
        return KEY_NONE;
    }

    if (stable_count < KEY_DEBOUNCE_COUNT) {
        stable_count++;
        return KEY_NONE;
    }

    if (stable_key != candidate) {
        stable_key = candidate;
        if (stable_key != KEY_NONE) {
            return stable_key;
        }
    }

    return KEY_NONE;
}

static void buzzer_on(void)
{
    xl9555_pin_write(BEEP_IO, 0);
}

static void buzzer_off(void)
{
    xl9555_pin_write(BEEP_IO, 1);
}

static void beep_force_off(void)
{
    for (int retry = 0; retry < 3; retry++) {
        buzzer_off();
        if (xl9555_pin_read(BEEP_IO) != 0) {
            return;
        }
    }
}

static void stop_alerts(void)
{
    alarm_active = false;
    sos_active = false;
    alarm_level = false;
    beep_force_off();
    led_off();
}

static void print_mode(void)
{
    static const char *mode_names[] = {"Basic", "Alarm", "Count"};
    printf("Mode %d: %s\r\n", current_mode, mode_names[current_mode]);
}

static void switch_mode(void)
{
    stop_alerts();
    current_mode = (current_mode + 1) % MODE_MAX;

    print_mode();
}

static void start_alarm(void)
{
    sos_active = false;
    alarm_active = true;
    alarm_level = true;
    alarm_tick = xTaskGetTickCount();
    buzzer_on();
    led_on();
}

static void start_sos(void)
{
    alarm_active = false;
    alarm_level = false;
    led_off();
    sos_active = true;
    sos_step = 0;
    sos_tick = xTaskGetTickCount();
    buzzer_on();
}

static void handle_key(int key)
{
    if (key == KEY_NONE) {
        return;
    }

    if (current_mode == MODE_BASIC) {
        switch (key) {
            case 0:
                buzzer_on();
                printf("KEY0 Press, Beep On\r\n");
                break;
            case 1:
                buzzer_off();
                printf("KEY1 Press, Beep Off\r\n");
                break;
            case 2:
                led_on();
                printf("KEY2 Press, LED On\r\n");
                break;
            case 3:
                led_off();
                printf("KEY3 Press, LED Off\r\n");
                break;
            default:
                break;
        }
        return;
    }

    if (current_mode == MODE_ALARM) {
        switch (key) {
            case 0:
                start_alarm();
                printf("KEY0 Press, Sound-Light Alarm On\r\n");
                break;
            case 1:
                alarm_active = false;
                alarm_level = false;
                buzzer_off();
                led_off();
                printf("KEY1 Press, Sound-Light Alarm Off\r\n");
                break;
            case 2:
                start_sos();
                printf("KEY2 Press, SOS On\r\n");
                break;
            case 3:
                sos_active = false;
                buzzer_off();
                printf("KEY3 Press, SOS Off\r\n");
                break;
            default:
                break;
        }
        return;
    }
    switch (key) {
        case 0:
            key_counter++;
                buzzer_off(); 
            printf("KEY0 Press, Count = %ld\r\n", (long)key_counter);
            break;
        case 1:
            key_counter--;
                buzzer_off(); 
            printf("KEY1 Press, Count = %ld\r\n", (long)key_counter);
            break;
        case 2:
            if (key_counter % 2 == 0) {
                led_off();
                    buzzer_off(); 
                printf("KEY2 Press, Count Even, LED Off\r\n");
            } else {
                led_on();
                    buzzer_off(); 
                printf("KEY2 Press, Count Odd, LED On\r\n");
            }
            break;
        case 3:
            key_counter = 0;
            printf("KEY3 Press, Count Cleared\r\n");
            break;
        default:
            break;
    }
}

static void update_alarm(TickType_t now)
{
    if (!alarm_active || now - alarm_tick < pdMS_TO_TICKS(ALARM_HALF_PERIOD_MS)) {
        return;
    }

    alarm_tick = now;
    alarm_level = !alarm_level;
    if (alarm_level) {
        buzzer_on();
        led_on();
    } else {
        buzzer_off();
        led_off();
    }
}

static void update_sos(TickType_t now)
{
    if (!sos_active || now - sos_tick < pdMS_TO_TICKS(sos_pattern[sos_step].duration_ms)) {
        return;
    }

    sos_tick = now;
    sos_step = (sos_step + 1) % (sizeof(sos_pattern) / sizeof(sos_pattern[0]));
    if (sos_pattern[sos_step].beep_on) {
        buzzer_on();
    } else {
        buzzer_off();
    }
}

static void print_status(void)
{
    bool beep_state = xl9555_pin_read(BEEP_IO) != 0;
    bool led_state = gpio_get_level(LED_GPIO) != 0;

    printf("Mode: %d, Count: %ld, Beep: %s, LED: %s\r\n",
           current_mode, (long)key_counter,
           beep_state ? "On" : "Off", led_state ? "On" : "Off");
}

static void reset_system_state(void)
{
    stop_alerts();
    current_mode = MODE_BASIC;
    key_counter = 0;
    printf("System Reset, Mode: 0, Count: 0, Beep: Off, LED: Off\r\n");
}

static void execute_uart_command(const char *command)
{
    if (strcmp(command, "status") == 0) {
        print_status();
    } else if (strcmp(command, "reset") == 0) {
        reset_system_state();
    } else {
        printf("Unknown Command: %s\r\n", command);
    }
}

static void handle_uart(void)
{
    static char command[32];
    static size_t command_length;
    uint8_t data[16];
    int length = uart_receive_data(UART_PORT_NUM, data, sizeof(data), 0);

    for (int i = 0; i < length; i++) {
        char ch = (char)data[i];

        if (ch == '\r' || ch == '\n') {
            if (command_length > 0) {
                command[command_length] = '\0';
                execute_uart_command(command);
                command_length = 0;
            }
        } else if (ch == '\b' || ch == 127) {
            if (command_length > 0) {
                command_length--;
            }
        } else if (command_length < sizeof(command) - 1) {
            command[command_length++] = ch;
        } else {
            command_length = 0;
            printf("UART Command Too Long\r\n");
        }
    }
}

void app_main(void)
{
    QueueHandle_t boot_event_queue = xQueueCreate(8, sizeof(uint32_t));
    uint32_t boot_event;
    TickType_t last_boot_tick = 0;

    uart_init();
    led_init();
    xl9555_init(iic_init(I2C_NUM_0));
    stop_alerts();

    if (boot_event_queue == NULL) {
        printf("BOOT event queue creation failed\r\n");
        return;
    }

    EXIT_init(boot_event_queue);
    print_mode();

    while (1) {
        TickType_t now = xTaskGetTickCount();

        if (xQueueReceive(boot_event_queue, &boot_event, 0) == pdPASS &&
            now - last_boot_tick >= pdMS_TO_TICKS(BOOT_DEBOUNCE_MS) &&
            gpio_get_level(BOOT_BUTTON_GPIO) == 0) {
            last_boot_tick = now;
            switch_mode();
        }

        handle_uart();
        handle_key(key_scan_event());
        update_alarm(now);
        update_sos(now);

        if (current_mode == MODE_COUNT) {
            buzzer_off();
        }

        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
