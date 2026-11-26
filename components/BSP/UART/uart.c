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

/**
 * @brief  通过串口发送字符串数据
 * @param  data: 要发送的字符串（以 '\0' 结尾）
 * @note   内部自动计算字符串长度，逐字节发送
 ESP32 单片机 ──→ 上位机（电脑）/ 其他设备

 */
void uart_send(const char *data)
{
    /* 入参检查：指针为空直接返回，防止空指针解引用崩溃 */
    if (data == NULL) return;

    /* 计算字符串长度（不含 '\0' 结束符） */
    size_t len = strlen(data);

    /**
     * 阻塞式发送数据到串口
     * 参数：串口号、数据缓冲区、发送字节数
     * UART_PORT_NUM 是你在 uart.h 中定义的宏（如 UART_NUM_0）
     */
    uart_write_bytes(UART_PORT_NUM, data, len);
}

/**
 * @brief  从指定串口接收数据
 * @param  uart_num:       串口号（UART_NUM_0 / UART_NUM_1 / UART_NUM_2）
 * @param  buf:            接收缓冲区，用于存放读到的数据
 * @param  length:         期望读取的最大字节数
 * @param  ticks_to_wait:  等待超时时间（FreeRTOS tick 数）
 *                         - portMAX_DELAY : 一直等到收够数据
 *                         - pdMS_TO_TICKS(100) : 最多等100ms
 *                         - 0 : 不等待，立即返回
 * @retval 实际读到的字节数（0 = 超时没收到数据）
 * @note   此函数带阻塞机制，超时后返回已收到的字节数
 */
int uart_receive_data(uart_port_t uart_num, void *buf, uint32_t length, TickType_t ticks_to_wait)
{
    /* 调用 ESP-IDF 官方 API 读取串口数据，返回值即实际接收字节数 */
    return uart_read_bytes(uart_num, buf, length, ticks_to_wait);
}
