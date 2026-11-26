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
static void print_counter(uint32_t counter)
{
  char message[48];
  snprintf(message, sizeof(message), "Counter: %lu\r\n", (unsigned long)counter);
  uart_send(message);
}

static void update_counter(uint32_t counter)
{
  gpio_set_level(LED_GPIO, counter % 3 == 0);
  print_counter(counter);
}

static void handle_serial_byte(char data, uint32_t *counter)
{
  static char get_command[3];
  static size_t get_length = 0;

  if (data == '+') {
    get_length = 0;
    if (*counter < UINT32_MAX) {
      (*counter)++;
      update_counter(*counter);
    } else {
      uart_send("Counter overflow\r\n");
    }
    return;
  }

  if (data == '-') {
    get_length = 0;
    if (*counter > 0) {
      (*counter)--;
      update_counter(*counter);
    } else {
      uart_send("Counter minimum: 0\r\n");
    }
    return;
  }

  if (data == '\r' || data == '\n') {
    get_length = 0;
    return;
  }

  if (get_length < sizeof(get_command)) {
    get_command[get_length++] = data;
  }

  if (get_length == sizeof(get_command)) {
    if (memcmp(get_command, "get", sizeof(get_command)) == 0) {
      print_counter(*counter);
    }
    get_length = 0;
  }
}

void app_main(void)
{
  uart_init();
  led_init();
  xl9555_init(iic_init(I2C_NUM_0));

  QueueHandle_t boot_event_queue = xQueueCreate(4, sizeof(uint32_t));
  if (boot_event_queue == NULL) {
    uart_send("Queue create failed\r\n");
    return;
  }

  EXIT_init(boot_event_queue);

  uint32_t counter = 0;
  uint32_t boot_event;
  TickType_t last_boot_tick = 0;
  char buff_data[RX_BUF_SIZE];

  update_counter(counter);

  while (1) {
    beep_key();
    if (xQueueReceive(boot_event_queue, &boot_event, 0) == pdTRUE) {
      TickType_t now = xTaskGetTickCount();
      if (now - last_boot_tick >= pdMS_TO_TICKS(200)) {
        last_boot_tick = now;
        if (counter <= UINT32_MAX / 2) {
          counter *= 2;
          update_counter(counter);
        } else {
          uart_send("Counter overflow\r\n");
        }
      }
    }

    int received = uart_receive_data(UART_NUM_0, buff_data, sizeof(buff_data),
                                     pdMS_TO_TICKS(50));
    for (int i = 0; i < received; i++) {
      handle_serial_byte(buff_data[i], &counter);

    }
  }
}
