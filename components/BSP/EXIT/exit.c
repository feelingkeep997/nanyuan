#include "exit.h"

static QueueHandle_t boot_event_queue;

static void IRAM_ATTR boot_button_isr_handler(void *arg)
{
  BaseType_t higher_priority_task_woken = pdFALSE;
  uint32_t event = 1;

  if (boot_event_queue != NULL) {
    xQueueSendFromISR(boot_event_queue, &event, &higher_priority_task_woken);
  }

  if (higher_priority_task_woken == pdTRUE) {
    portYIELD_FROM_ISR();
  }
}

void EXIT_init(QueueHandle_t event_queue)
{
  boot_event_queue = event_queue;

  gpio_config_t cfg = {
      .pin_bit_mask = 1ULL << BOOT_BUTTON_GPIO,
      .mode = GPIO_MODE_INPUT,
      .pull_up_en = GPIO_PULLUP_ENABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_NEGEDGE,
  };

  /*
      中断信号产生（外部硬件触发，如按键按下产生上升沿）
            ↓
    GPIO 中断公共服务（gpio_install_isr_service 安装的默认 ISR）
            ↓
    分发给对应的回调函数（gpio_isr_handler_add 注册的你的函数）
            ↓
    执行你的中断处理代码


  */
  gpio_config(&cfg);
  gpio_install_isr_service(0);
  gpio_isr_handler_add(BOOT_BUTTON_GPIO, boot_button_isr_handler, NULL);
}