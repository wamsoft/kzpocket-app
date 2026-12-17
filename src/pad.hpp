// パッドとキーボードを PocketJS のボタン (POCKET_BUTTON_*) にする
//
// PocketJS のボタンの名前は PSP のもので、決定が ○ (CIRCLE)、戻るが × (CROSS)、ほかに △ (TRIANGLE) と □ (SQUARE)。
// 実際のボタンへの割り当ては「刻印」で決める (SDL_GetGamepadButtonLabel):
//   刻印 A → ○ (決定)、B → × (戻る)、X → △、Y → □
// SDL3 の SOUTH / EAST / WEST / NORTH は位置の名前なので、同じ位置でも機種や設定で刻印が変わる
// (任天堂配置なら右が A、Xbox 配置なら下が A)。刻印で決めれば、hako の HAKO_PAD_LAYOUT が position でも label でも、
// 物理的な A が決定になる。刻印の無いパッドは Xbox 配置とみなす (下 = A)。
//
// 方向キーは押しっぱなしでリピートする (最初は 0.4 秒、あとは 0.1 秒ごと)。左スティックも方向キーとして扱う。
// キーボード: 矢印 = 方向キー、Enter / Z = A、Esc / X = B、Space / S = X、Backspace / A = Y、
//            Q / W = L / R、Tab = SELECT、F1 = START
#pragma once

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <vector>

namespace kzapp {

class Pads {
public:
    /// SDL のイベントを見る。パッドの抜き差しがあったら true
    bool event(const SDL_Event& e);
    /// 今のボタン (POCKET_BUTTON_* の論理和)。now は SDL_GetTicks() (リピート用)
    uint32_t buttons(uint64_t now);
    /// UI に渡すパッドの情報 ({"connected", "name", "labels": {"confirm": "A", ...}})
    nlohmann::json describe() const;
    void closeAll();

private:
    struct Pad {
        SDL_Gamepad* pad = nullptr;
        SDL_JoystickID id = 0;
        SDL_GamepadButton face[4] = {};   // ○ × △ □ に割り当てたボタン
    };
    std::vector<Pad> pads_;
    bool keys_[SDL_SCANCODE_COUNT] = {};

    uint32_t held_ = 0;          // 前のフレームの方向キー
    uint64_t heldSince_[4] = {}; // 方向キーごとに押し始めた時刻
    uint64_t nextRepeat_[4] = {};

    void open(SDL_JoystickID id);
    uint32_t raw() const;
};

} // namespace kzapp
