// 打地鼠游戏核心实现：负责 XL9555 按键扫描、LVGL 界面、计分和游戏任务生命周期。
#include "game.h"

#include <esp_log.h>
#include <esp_random.h>
#include <nvs.h>

#include "board.h"
#include "display/display.h"

#define TAG "MoleGame"

namespace {

// 每轮游戏时长、主循环帧间隔和最高等级。
constexpr uint32_t kRoundMs = 60000;
constexpr uint32_t kFrameMs = 15;
constexpr int kMaxLevel = 9;
// 四个地鼠洞在 320x240 屏幕上的坐标及对应物理按键名称。
constexpr int kHoleX[4] = {8, 172, 8, 172};
constexpr int kHoleY[4] = {56, 56, 148, 148};
constexpr const char* kHoleKey[4] = {"KEY0", "KEY1", "KEY2", "KEY3"};

// 创建一个位置、颜色固定的文本标签，调用方再设置具体文字。
lv_obj_t* CreateLabel(lv_obj_t* parent, int x, int y, lv_color_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_style_text_color(label, color, 0);
    return label;
}

}

Game& Game::GetInstance() {
    static Game instance;
    return instance;
}

bool Game::IsRunning() const {
    return running_.load();
}

int Game::GetScore() const {
    return static_cast<int>(score_.load());
}

uint32_t Game::NowMs() {
    return static_cast<uint32_t>(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

uint32_t Game::GameLevel() const {
    // 每得 5 分提升一级，等级限制在 1～9。
    uint32_t level = score_.load() / 5 + 1;
    return level > kMaxLevel ? kMaxLevel : level;
}

uint32_t Game::MoleTime() const {
    // 等级越高，地鼠停留时间越短，但不少于 300 ms。
    uint32_t level = GameLevel();
    uint32_t time = 1100 - (level - 1) * 90;
    return time < 300 ? 300 : time;
}

uint32_t Game::GapTime() const {
    // 等级越高，两只地鼠之间的间隔越短，但不少于 100 ms。
    uint32_t level = GameLevel();
    uint32_t time = 350 - (level - 1) * 25;
    return time < 100 ? 100 : time;
}

void Game::BestLoad() {
    // NVS 中没有记录时保持默认值 0，不影响游戏启动。
    nvs_handle_t handle;
    if (nvs_open("mole", NVS_READONLY, &handle) == ESP_OK) {
        uint32_t value = 0;
        if (nvs_get_u32(handle, "best", &value) == ESP_OK) {
            best_ = value;
        }
        nvs_close(handle);
    }
}

void Game::BestSave() {
    // 仅在刷新最高分时调用，减少 Flash 写入次数。
    nvs_handle_t handle;
    if (nvs_open("mole", NVS_READWRITE, &handle) == ESP_OK) {
        nvs_set_u32(handle, "best", best_);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

bool Game::InitializeInput() {
    // 复用板级代码已经创建的 I2C_NUM_0 总线，避免重复初始化总线。
    i2c_master_bus_handle_t bus = nullptr;
    esp_err_t err = i2c_master_get_bus_handle(I2C_NUM_0, &bus);
    if (err != ESP_OK || bus == nullptr) {
        ESP_LOGW(TAG, "Cannot share XL9555 I2C bus: %s", esp_err_to_name(err));
        return false;
    }

    // 原理图中 XL9555 的 A2/A1/A0 均接地，因此 7 位设备地址为 0x20。
    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address = 0x20;
    config.scl_speed_hz = 100000;
    err = i2c_master_bus_add_device(bus, &config, &input_device_);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot open XL9555 input: %s", esp_err_to_name(err));
        input_device_ = nullptr;
        return false;
    }
    return true;
}

void Game::DeinitializeInput() {
    // 只移除游戏添加的设备句柄，不销毁其他模块仍在使用的 I2C 总线。
    if (input_device_ != nullptr) {
        i2c_master_bus_rm_device(input_device_);
        input_device_ = nullptr;
    }
}

int Game::ScanKeys() {
    if (input_device_ == nullptr) {
        return -1;
    }

    // XL9555 寄存器 0x01 是端口 1 输入值，KEY0～KEY3 使用该端口高四位。
    uint8_t reg = 0x01;
    uint8_t value = 0;
    esp_err_t err = i2c_master_transmit_receive(input_device_, &reg, 1, &value, 1, 20);
    if (err != ESP_OK) {
        // 读取失败按未按键处理；错误日志限频为每秒最多一条，避免阻塞游戏任务。
        static uint32_t last_error_log = 0;
        uint32_t now = NowMs();
        if (now - last_error_log >= 1000) {
            ESP_LOGW(TAG, "XL9555 key scan failed: %s", esp_err_to_name(err));
            last_error_log = now;
        }
        return -1;
    }

    // 按键按下时对应引脚被拉低，取反后高四位为 1 即表示按下。
    uint8_t pressed = static_cast<uint8_t>(~value) & 0xF0;
    for (int i = 0; i < 4; ++i) {
        // 原理图位序为 KEY0=P1.7、KEY1=P1.6、KEY2=P1.5、KEY3=P1.4。
        if ((pressed & (1U << (7 - i))) != 0) {
            return i;
        }
    }
    return -1;
}

void Game::SetBuzzer(bool on) {
    if (input_device_ == nullptr) {
        return;
    }

    // BEEP 接在 XL9555 的 IO0_3，输出端口 0 对应寄存器 0x02。
    // 先读取再修改 bit3，避免覆盖 SPK_EN 等同端口外设的输出状态。
    uint8_t reg = 0x02;
    uint8_t value = 0;
    esp_err_t err = i2c_master_transmit_receive(input_device_, &reg, 1, &value, 1, 20);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot read buzzer output: %s", esp_err_to_name(err));
        return;
    }

    constexpr uint8_t kBuzzerMask = 1U << 3;
    // 官方示例中 BEEP_IO=0 打开蜂鸣器、BEEP_IO=1 关闭蜂鸣器。
    if (on) {
        value = static_cast<uint8_t>(value & ~kBuzzerMask);
    } else {
        value = static_cast<uint8_t>(value | kBuzzerMask);
    }

    uint8_t data[2] = {reg, value};
    err = i2c_master_transmit(input_device_, data, sizeof(data), 20);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot write buzzer output: %s", esp_err_to_name(err));
    }
}

void Game::Beep() {
    // 只设置状态和剩余时间，由 PlayUpdate() 到时关闭，不阻塞按键扫描和界面刷新。
    constexpr uint32_t kBeepMs = 80;
    SetBuzzer(true);
    beep_left_ = kBeepMs;
}

void Game::CreateUi() {
    // 创建覆盖整个屏幕的根容器，并置于前台以遮挡语音助手界面。
    root_ = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(root_);
    lv_obj_set_pos(root_, 0, 0);
    lv_obj_set_size(root_, display_->width(), display_->height());
    lv_obj_set_style_bg_color(root_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(root_);

    // 顶部 HUD：当前分数、等级、历史最高分和剩余时间。
    score_label_ = CreateLabel(root_, 4, 4, lv_color_hex(0xFFFF00));
    level_label_ = CreateLabel(root_, 76, 4, lv_color_hex(0x00FFFF));
    best_label_ = CreateLabel(root_, 132, 4, lv_color_hex(0x00FF00));
    time_label_ = CreateLabel(root_, 256, 4, lv_color_white());

    lv_obj_t* hint = CreateLabel(root_, 4, 30, lv_color_white());
    lv_label_set_text(hint, "KEY0-3: HIT   SAY EXIT TO QUIT");
    lv_obj_set_style_bg_color(root_, lv_color_black(), 0);
    lv_obj_set_style_border_color(root_, lv_color_hex(0x808080), 0);

    // 创建四个地鼠洞；洞对象负责边框和键名，地鼠对象单独控制显隐。
    for (int i = 0; i < 4; ++i) {
        holes_[i] = lv_obj_create(root_);
        lv_obj_remove_style_all(holes_[i]);
        lv_obj_set_pos(holes_[i], kHoleX[i], kHoleY[i]);
        lv_obj_set_size(holes_[i], 140, 86);
        lv_obj_set_style_bg_color(holes_[i], lv_color_hex(0x000080), 0);
        lv_obj_set_style_bg_opa(holes_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(holes_[i], 1, 0);
        lv_obj_set_style_border_color(holes_[i], lv_color_hex(0x808080), 0);
        lv_obj_set_style_radius(holes_[i], 5, 0);
        lv_obj_clear_flag(holes_[i], LV_OBJ_FLAG_SCROLLABLE);

        moles_[i] = lv_obj_create(holes_[i]);
        lv_obj_remove_style_all(moles_[i]);
        lv_obj_set_size(moles_[i], 64, 48);
        lv_obj_align(moles_[i], LV_ALIGN_TOP_MID, 0, 8);
        lv_obj_set_style_bg_color(moles_[i], lv_color_hex(0xFFFF00), 0);
        lv_obj_set_style_bg_opa(moles_[i], LV_OPA_COVER, 0);
        lv_obj_set_style_radius(moles_[i], 18, 0);
        lv_obj_clear_flag(moles_[i], LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* face = lv_label_create(moles_[i]);
        lv_label_set_text(face, "o   o\n  ---");
        lv_obj_set_style_text_color(face, lv_color_black(), 0);
        lv_obj_set_style_text_align(face, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(face);

        lv_obj_t* key = lv_label_create(holes_[i]);
        lv_label_set_text(key, kHoleKey[i]);
        lv_obj_set_style_text_color(key, lv_color_white(), 0);
        lv_obj_align(key, LV_ALIGN_BOTTOM_MID, 0, -4);
        lv_obj_add_flag(moles_[i], LV_OBJ_FLAG_HIDDEN);
    }

    // 游戏结束遮罩默认隐藏，只在结算时显示。
    message_ = lv_obj_create(root_);
    lv_obj_remove_style_all(message_);
    lv_obj_set_size(message_, display_->width(), display_->height());
    lv_obj_set_style_bg_color(message_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(message_, LV_OPA_90, 0);
    lv_obj_clear_flag(message_, LV_OBJ_FLAG_SCROLLABLE);

    message_title_ = lv_label_create(message_);
    lv_obj_set_style_text_color(message_title_, lv_color_hex(0xFFFF00), 0);
    lv_obj_align(message_title_, LV_ALIGN_CENTER, 0, -72);

    message_detail_ = lv_label_create(message_);
    lv_obj_set_style_text_color(message_detail_, lv_color_white(), 0);
    lv_obj_set_style_text_align(message_detail_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(message_detail_, LV_ALIGN_CENTER, 0, 5);
    lv_obj_add_flag(message_, LV_OBJ_FLAG_HIDDEN);
}

void Game::DestroyUi() {
    // 删除根容器会递归删除全部子对象，之后清空指针便于下次重新创建。
    if (root_ != nullptr) {
        lv_obj_delete(root_);
        root_ = nullptr;
    }
    for (int i = 0; i < 4; ++i) {
        holes_[i] = nullptr;
        moles_[i] = nullptr;
    }
    message_ = nullptr;
    message_title_ = nullptr;
    message_detail_ = nullptr;
}

void Game::DrawHole(int index, bool with_mole) {
    if (moles_[index] == nullptr) {
        return;
    }
    if (with_mole) {
        lv_obj_remove_flag(moles_[index], LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(moles_[index], LV_OBJ_FLAG_HIDDEN);
    }
}

void Game::DrawHud() {
    uint32_t score = score_.load();
    // 向上取整显示剩余秒数，例如剩余 1 ms 时仍显示 1 秒。
    uint32_t second = (round_left_ + 999) / 1000;
    uint32_t level = GameLevel();

    // 只有数值发生变化时才更新标签，降低 LVGL 刷新开销。
    if (drawn_score_ != score) {
        drawn_score_ = score;
        lv_label_set_text_fmt(score_label_, "SC:%03u", static_cast<unsigned int>(score));
    }
    if (drawn_level_ != level) {
        drawn_level_ = level;
        lv_label_set_text_fmt(level_label_, "LV:%u", static_cast<unsigned int>(level));
    }
    if (drawn_best_ != best_) {
        drawn_best_ = best_;
        lv_label_set_text_fmt(best_label_, "BEST:%03u", static_cast<unsigned int>(best_));
    }
    if (drawn_sec_ != second) {
        drawn_sec_ = second;
        lv_label_set_text_fmt(time_label_, "T:%02u", static_cast<unsigned int>(second));
    }
}

void Game::DrawGameScreen() {
    // 隐藏结算层，并使 HUD 缓存失效，确保新一局立即完整刷新。
    lv_obj_add_flag(message_, LV_OBJ_FLAG_HIDDEN);
    drawn_score_ = 0xFFFFFFFFu;
    drawn_best_ = 0xFFFFFFFFu;
    drawn_level_ = 0xFFFFFFFFu;
    drawn_sec_ = 0xFFFFFFFFu;
    DrawHud();
    for (int i = 0; i < 4; ++i) {
        DrawHole(i, i == mole_pos_);
    }
}

void Game::DrawOverScreen(bool new_best) {
    lv_label_set_text(message_title_, "GAME OVER");
    lv_label_set_text_fmt(message_detail_,
                          "SCORE: %u\nLEVEL: %u\n%s: %u\n\nANY KEY: RESTART\nSAY EXIT TO QUIT",
                          static_cast<unsigned int>(score_.load()),
                          static_cast<unsigned int>(GameLevel()),
                          new_best ? "NEW BEST" : "BEST",
                          static_cast<unsigned int>(best_));
    lv_obj_remove_flag(message_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(message_);
}

void Game::StartRound() {
    // 重置一局游戏的数据，首只地鼠在 600 ms 后出现。
    score_.store(0);
    round_left_ = kRoundMs;
    mole_pos_ = -1;
    mole_left_ = 0;
    gap_left_ = 600;
    beep_left_ = 0;
    SetBuzzer(false);
    state_ = State::Play;

    DisplayLockGuard lock(display_);
    DrawGameScreen();
}

void Game::GameOver() {
    state_ = State::Over;
    mole_pos_ = -1;
    // 结算后不再执行 PlayUpdate()，因此这里必须主动关闭蜂鸣器。
    beep_left_ = 0;
    SetBuzzer(false);

    // 只有超过历史记录时才更新 NVS 并显示 NEW BEST。
    bool new_best = false;
    uint32_t score = score_.load();
    if (score > best_) {
        best_ = score;
        BestSave();
        new_best = true;
    }

    DisplayLockGuard lock(display_);
    DrawOverScreen(new_best);
}

void Game::HandleKey(int key) {
    // 结算界面下按任意键直接开始新一局。
    if (state_ == State::Over) {
        StartRound();
        return;
    }
    // 地鼠尚未出现或刚被击中时忽略按键，避免按键抖动把刚加的分数扣回。
    if (state_ != State::Play || mole_pos_ < 0) {
        return;
    }

    if (key == mole_pos_) {
        // 命中：加 1 分、短鸣一声、隐藏当前地鼠，并进入下一只地鼠的出现间隔。
        score_.fetch_add(1);
        Beep();
        DisplayLockGuard lock(display_);
        DrawHole(mole_pos_, false);
        mole_pos_ = -1;
        gap_left_ = GapTime();
    } else if (score_.load() > 0) {
        // 有地鼠但按错键才扣分，分数最低为 0。
        score_.fetch_sub(1);
    }
}

void Game::PlayUpdate(uint32_t dt) {
    // 蜂鸣器使用实际经过时间倒计时，到时关闭，整个鸣叫过程不阻塞游戏任务。
    if (beep_left_ > 0) {
        if (dt >= beep_left_) {
            beep_left_ = 0;
            SetBuzzer(false);
        } else {
            beep_left_ -= dt;
        }
    }

    // 使用实际帧间隔更新倒计时，避免 I2C 或 LVGL 耗时导致游戏计时变快或变慢。
    if (dt >= round_left_) {
        round_left_ = 0;
    } else {
        round_left_ -= dt;
    }

    if (round_left_ == 0) {
        GameOver();
        return;
    }

    if (mole_pos_ >= 0) {
        // 地鼠停留超时后隐藏，并进入下一只地鼠的出现间隔。
        if (dt >= mole_left_) {
            {
                DisplayLockGuard lock(display_);
                DrawHole(mole_pos_, false);
            }
            mole_pos_ = -1;
            gap_left_ = GapTime();
        } else {
            mole_left_ -= dt;
        }
    } else if (dt >= gap_left_) {
        // 间隔结束后随机选择一个洞，并按当前等级设置停留时间。
        mole_pos_ = static_cast<int>(esp_random() % 4);
        mole_left_ = MoleTime();
        DisplayLockGuard lock(display_);
        DrawHole(mole_pos_, true);
    } else {
        gap_left_ -= dt;
    }

    DisplayLockGuard lock(display_);
    DrawHud();
}

bool Game::Start() {
    // task_ 非空表示游戏已经启动，避免重复创建界面和任务。
    if (task_.load() != nullptr) {
        return true;
    }

    // 当前界面按 320x240 固定布局，其他尺寸下拒绝启动以避免控件越界。
    display_ = Board::GetInstance().GetDisplay();
    if (display_ == nullptr || display_->width() != 320 || display_->height() != 240) {
        ESP_LOGE(TAG, "Game requires an initialized 320x240 display");
        display_ = nullptr;
        return false;
    }

    BestLoad();
    if (!InitializeInput()) {
        display_ = nullptr;
        return false;
    }
    stop_requested_.store(false);
    running_.store(false);
    exit_waiter_ = xTaskGetCurrentTaskHandle();

    {
        DisplayLockGuard lock(display_);
        CreateUi();
    }

    // 游戏任务负责扫描按键和刷新界面，避免阻塞语音主任务。
    TaskHandle_t new_task = nullptr;
    BaseType_t result = xTaskCreate(TaskEntry, "mole_game", 6144, this, 4, &new_task);
    if (result != pdPASS) {
        ESP_LOGE(TAG, "Failed to create game task");
        {
            DisplayLockGuard lock(display_);
            DestroyUi();
        }
        DeinitializeInput();
        display_ = nullptr;
        exit_waiter_ = nullptr;
        return false;
    }

    task_.store(new_task);
    running_.store(true);
    ESP_LOGI(TAG, "Game started");
    return true;
}

void Game::Stop() {
    TaskHandle_t task = task_.load();
    if (task == nullptr) {
        return;
    }

    // 通知游戏任务尽快退出等待，再由 Run() 统一释放输入和界面资源。
    stop_requested_.store(true);
    xTaskNotifyGive(task);
    if (exit_waiter_ == xTaskGetCurrentTaskHandle()) {
        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000)) == 0) {
            ESP_LOGE(TAG, "Timed out waiting for game task");
        }
    }
}

void Game::TaskEntry(void* arg) {
    static_cast<Game*>(arg)->Run();
}

void Game::Run() {
    uint32_t last = NowMs();
    last_key_ = -1;
    StartRound();

    while (!stop_requested_.load()) {
        // 正常每 15 ms 唤醒一次；Stop() 可通过任务通知立即唤醒。
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(kFrameMs));
        if (stop_requested_.load()) {
            break;
        }

        uint32_t now = NowMs();
        uint32_t dt = now - last;
        last = now;

        int key = ScanKeys();
        // 只有从未按键变为按下时才处理，持续按住不会重复加分或扣分。
        if (key >= 0 && last_key_ < 0) {
            ESP_LOGI(TAG, "Key down: KEY%d, mole=%d, score=%u", key, mole_pos_,
                     static_cast<unsigned int>(score_.load()));
            HandleKey(key);
            ESP_LOGI(TAG, "Key handled: score=%u", static_cast<unsigned int>(score_.load()));
        }
        last_key_ = key;

        if (state_ == State::Play) {
            PlayUpdate(dt);
        }
    }

    // 退出前关闭蜂鸣器并释放资源，避免退出游戏后仍持续鸣叫。
    beep_left_ = 0;
    SetBuzzer(false);
    DeinitializeInput();
    {
        DisplayLockGuard lock(display_);
        DestroyUi();
    }
    display_ = nullptr;
    running_.store(false);
    task_.store(nullptr);

    // 通知正在 Stop() 中等待的任务，然后删除当前游戏任务。
    TaskHandle_t waiter = exit_waiter_;
    exit_waiter_ = nullptr;
    if (waiter != nullptr) {
        xTaskNotifyGive(waiter);
    }
    ESP_LOGI(TAG, "Game exited");
    vTaskDelete(nullptr);
}