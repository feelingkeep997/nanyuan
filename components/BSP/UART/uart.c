#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "uart.h"
#include "driver/uart.h"



void uart_init(void) {
  uart_config_t uart_config = {
      .baud_rate = UART_BAUD_RATE,
      .data_bits = UART_DATA_8_BITS,
      .parity = UART_PARITY_DISABLE,
      .stop_bits = UART_STOP_BITS_1,
      .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
      .source_clk = UART_SCLK_DEFAULT,
  };

  uart_param_config(UART_PORT_NUM, &uart_config);
  uart_set_pin(UART_PORT_NUM, UART_TX_PIN, UART_RX_PIN,
               UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
  uart_driver_install(UART_PORT_NUM, RX_BUF_SIZE * 2, RX_BUF_SIZE * 2, 20, NULL, 0);
}

void uart_send(const char *data)
{
    if (data == NULL) return;

    size_t len = strlen(data);
    uart_write_bytes(UART_PORT_NUM, data, len);
}

int uart_receive_data(uart_port_t uart_num, void *buf, uint32_t length, TickType_t ticks_to_wait)
{
    return uart_read_bytes(uart_num, buf, length, ticks_to_wait);
}