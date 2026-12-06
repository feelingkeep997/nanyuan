#ifndef GAME_H
#define GAME_H

#include <atomic>
#include <cstdint>

#include <driver/i2c_master.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lvgl.h>

class Display;

// 打地鼠游戏的状态与资源封装。
// 界面刷新和按键扫描运行在独立 FreeRTOS 任务中，外部通过 Start/Stop 控制游戏。
class Game {
public:
    // 获取全局唯一的游戏实例。
    static Game& GetInstance();

    // 启动游戏；已经运行时重复调用会直接返回 true。
    bool Start();
    // 请求游戏退出，并在符合调用上下文时等待资源清理完成。
    void Stop();
    // 查询游戏任务是否正在运行。
    bool IsRunning() const;
    // 获取当前分数，供 IoT 属性等外部接口读取。
    int GetScore() const;

private:
    enum class State {
        Play,  // 正在游戏，处理按键并更新倒计时。
        Over,  // 本轮结束，等待任意按键重新开始。
    };

    // 构造函数私有化，确保只能通过 GetInstance() 获取实例。
    Game() = default;

    // FreeRTOS 任务入口及毫秒计时工具。
    static void TaskEntry(void* arg);
    static uint32_t NowMs();

    // 游戏主循环和一轮游戏的状态控制。
    void Run();
    void StartRound();
    void GameOver();
    void HandleKey(int key);
    void PlayUpdate(uint32_t dt);

    // LVGL 界面的创建、销毁和局部刷新。
    void CreateUi();
    void DestroyUi();
    void DrawHole(int index, bool with_mole);
    void DrawHud();
    void DrawGameScreen();
    void DrawOverScreen(bool new_best);

    // 根据分数计算等级，以及当前等级对应的地鼠显示时间和出现间隔。
    uint32_t GameLevel() const;
    uint32_t MoleTime() const;
    uint32_t GapTime() const;

    // 从 NVS 读取或保存历史最高分。
    void BestLoad();
    void BestSave();

    // 初始化和扫描 XL9555 上的 KEY0～KEY3。
    bool InitializeInput();
    void DeinitializeInput();
    int ScanKeys();

    // 控制低电平有效的蜂鸣器，并启动一次非阻塞短鸣。
    void SetBuzzer(bool on);
    void Beep();

    // 跨任务访问的运行状态、分数和任务句柄使用原子变量。
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_requested_{false};
    std::atomic<uint32_t> score_{0};
    std::atomic<TaskHandle_t> task_{nullptr};
    // 启动游戏时的任务句柄，用于退出时同步等待游戏任务结束。
    TaskHandle_t exit_waiter_ = nullptr;

    // 显示对象由 Board 持有；输入设备由游戏启动和退出时创建、移除。
    Display* display_ = nullptr;
    i2c_master_dev_handle_t input_device_ = nullptr;

    // 一轮游戏的运行状态，时间单位均为毫秒。
    State state_ = State::Over;
    uint32_t best_ = 0;
    uint32_t round_left_ = 0;
    uint32_t mole_left_ = 0;
    uint32_t gap_left_ = 0;
    // 蜂鸣器剩余鸣叫时间；0 表示当前不需要关闭蜂鸣器。
    uint32_t beep_left_ = 0;
    // 当前地鼠洞编号；-1 表示当前没有地鼠。
    int mole_pos_ = -1;
    // 上一次扫描到的按键，用于只在“未按下 -> 按下”的边沿处理一次。
    int last_key_ = -1;

    // 记录已绘制的 HUD 内容，数值未变化时避免重复更新 LVGL 标签。
    uint32_t drawn_score_ = 0xFFFFFFFFu;
    uint32_t drawn_best_ = 0xFFFFFFFFu;
    uint32_t drawn_level_ = 0xFFFFFFFFu;
    uint32_t drawn_sec_ = 0xFFFFFFFFu;

    // LVGL 对象指针；删除 root_ 时其子对象会一并删除。
    lv_obj_t* root_ = nullptr;
    lv_obj_t* holes_[4] = {};
    lv_obj_t* moles_[4] = {};
    lv_obj_t* score_label_ = nullptr;
    lv_obj_t* level_label_ = nullptr;
    lv_obj_t* best_label_ = nullptr;
    lv_obj_t* time_label_ = nullptr;
    lv_obj_t* message_ = nullptr;
    lv_obj_t* message_title_ = nullptr;
    lv_obj_t* message_detail_ = nullptr;
};

#endif