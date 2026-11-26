#ifndef UART_H
#define UART_H

#include "driver/gpio.h"
#include "driver/uart.h"

#define UART_PORT_NUM      UART_NUM_0
#define UART_TX_PIN        GPIO_NUM_43
#define UART_RX_PIN        GPIO_NUM_44
#define UART_BAUD_RATE     115200
#define RX_BUF_SIZE        1024

void uart_init(void);
void uart_send(const char *data);
int uart_receive_data(uart_port_t uart_num, void *buf, uint32_t length, TickType_t ticks_to_wait);

#endif
