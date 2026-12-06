// 将打地鼠游戏注册为小智 IoT 设备，提供运行状态、分数以及启动和退出方法。
#include "game.h"

#include <esp_log.h>

#include "iot/thing.h"
#include "iot/thing_manager.h"

#define TAG "GameThing"

namespace iot {

// GameThing 只负责 IoT 描述和方法转发，具体游戏逻辑由全局 Game 实例实现。
class GameThing final : public Thing {
public:
    GameThing() : Thing("Game", "打地鼠游戏，使用开发板 KEY0 到 KEY3 击打四个地鼠洞") {
        // 只读属性：云端或本地命令处理逻辑可查询游戏状态和当前分数。
        properties_.AddBooleanProperty("running", "游戏是否正在运行", []() {
            return ::Game::GetInstance().IsRunning();
        });
        properties_.AddNumberProperty("score", "当前游戏分数", []() {
            return ::Game::GetInstance().GetScore();
        });

        // 启动和退出均不需要参数，返回值通过日志记录启动失败原因。
        methods_.AddMethod("Start", "当用户说打开游戏、进入游戏、开始游戏或要玩打地鼠时调用", ParameterList(),
                           [](const ParameterList&) {
                               ESP_LOGI(TAG, "Game.Start received");
                               if (!::Game::GetInstance().Start()) {
                                   ESP_LOGE(TAG, "Unable to start game");
                               }
                           });
        methods_.AddMethod("Exit", "当游戏运行中用户说退出、退出游戏、关闭游戏或结束游戏时调用", ParameterList(),
                           [](const ParameterList&) {
                               ESP_LOGI(TAG, "Game.Exit received");
                               ::Game::GetInstance().Stop();
                           });
    }

    // 输出完整描述便于确认 Game 设备已包含在发送给服务器的设备列表中。
    std::string GetDescriptorJson() override {
        std::string descriptor = Thing::GetDescriptorJson();
        ESP_LOGI(TAG, "Game descriptor included: %s", descriptor.c_str());
        return descriptor;
    }
};

namespace {

// 利用静态初始化完成注册，无需在板级初始化代码中额外调用注册函数。
const bool kGameThingRegistered = []() {
    ThingManager::GetInstance().AddThing(new GameThing());
    ESP_LOGI(TAG, "Game IoT registered");
    return true;
}();

}

}