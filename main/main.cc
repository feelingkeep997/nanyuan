// 包含ESP32日志功能头文件，用于日志输出（如ESP_LOGI、ESP_LOGW等）
#include <esp_log.h>
// 包含ESP32错误码定义头文件，用于错误处理（如ESP_OK、ESP_ERR_*等）
#include <esp_err.h>
// 包含NVS（非易失性存储）功能头文件，用于操作非易失性存储
#include <nvs.h>
// 包含NVS闪存初始化头文件，用于NVS闪存的初始化和管理
#include <nvs_flash.h>
// 包含GPIO（通用输入输出）驱动头文件，用于GPIO引脚操作
#include <driver/gpio.h>
// 包含ESP32事件循环功能头文件，用于事件处理机制
#include <esp_event.h>

// 包含应用程序类头文件，用于访问Application类的定义
#include "application.h"
// 包含系统信息工具类头文件，用于获取系统运行时信息
#include "system_info.h"

// 定义日志标签，用于在日志输出中标识当前模块（此处为"main"模块）
#define TAG "main"

// 声明C语言风格的app_main函数（因ESP32 SDK要求C链接），作为应用程序入口点
extern "C" void app_main(void)
{
    // 初始化默认的ESP32事件循环，用于处理系统事件（如WiFi、蓝牙事件等）
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 初始化NVS闪存，用于存储非易失性数据（如WiFi配置、设备参数等）
    esp_err_t ret = nvs_flash_init();
    // 检查NVS初始化结果：若返回"无空闲页"或"新版本发现"错误（通常是首次使用或版本不兼容）
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // 输出警告日志：提示NVS闪存需要擦除以修复损坏
        ESP_LOGW(TAG, "Erasing NVS flash to fix corruption");
        // 擦除NVS闪存，解决"无空闲页"或"版本不兼容"问题
        ESP_ERROR_CHECK(nvs_flash_erase());
        // 擦除后重新初始化NVS闪存
        ret = nvs_flash_init();
    }
    // 检查NVS初始化/重新初始化结果，若失败则触发错误处理（程序终止并输出错误信息）
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "i am teacher.wen\r\n");
    
    // 获取Application单例实例并调用Start()方法，启动应用程序主逻辑
    Application::GetInstance().Start();

    // 进入无限循环，用于周期性执行系统状态监控任务
    while (true) {
        // 调用FreeRTOS延时函数，使当前任务阻塞10000ms（10秒），释放CPU资源
        vTaskDelay(10000 / portTICK_PERIOD_MS);
        // 获取当前内部SRAM（片内内存）的空闲大小（单位：字节），MALLOC_CAP_INTERNAL表示仅统计内部RAM
        int free_sram = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        // 获取自系统启动以来内部SRAM的最小空闲大小（单位：字节），用于监控内存使用峰值
        int min_free_sram = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
        // 输出INFO级日志，显示当前内部SRAM空闲大小和最小空闲大小，用于内存监控
        ESP_LOGI(TAG, "Free internal: %u minimal internal: %u", free_sram, min_free_sram);
    }
}