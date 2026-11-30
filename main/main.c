#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "iic.h"
#include "spi.h"
#include "xl9555.h"
#include "lcd.h"

// happy.c 没有配套头文件，这里声明图片数组（64x64，RGB565，共 8192 字节）
extern const unsigned char g_image_happy_64x64[8192];

void app_main(void) {
  // 初始化IIC0总线，返回I2C主设备对象（XL9555通过IIC控制LCD的电源和复位）
  i2c_obj_t i2c0_master = iic_init(I2C_NUM_0);

  // 初始化SPI2总线（LCD的命令/数据通过SPI传输）
  spi2_init();

  // 初始化IO扩展芯片XL9555（LCD背光、复位引脚由它控制）
  xl9555_init(i2c0_master);
  xl9555_pin_write(BEEP_IO,1);
  // 初始化LCD显示屏（分辨率、方向等参数）
  lcd_init();

  // 清屏，整个屏幕背景设为黑色
  lcd_clear(BLACK);

  // 显示 happy.c 中的图片：起点(0, 0)，宽64、高64，RGB565 数据
  lcd_display_picture(0, 0, 64, 64, (uint8_t *)g_image_happy_64x64);

  // 在图片下方显示字符串，白色字体、黑色背景
  // 注意：32号字体点阵里没有"哈"字模，只有16号字体点阵包含"哈"字，所以这里用16号字体
  lcd_display_string(0, 72, WHITE, BLACK, 16, "哈哈哈哈哈");

  // 主循环（保持程序运行）
  while (1) {
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
