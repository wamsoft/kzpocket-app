#include "pad.hpp"

#include <pocket_drivers.h>

#include <algorithm>
#include <string>

namespace kzapp {
namespace {

// 方向キーのリピート (ms)
constexpr uint64_t kRepeatDelay = 400;
constexpr uint64_t kRepeatInterval = 100;
// スティックとトリガーのしきい値
constexpr Sint16 kStick = 16000;
constexpr Sint16 kTrigger = 16000;

constexpr uint32_t kDirs[4] = {POCKET_BUTTON_UP, POCKET_BUTTON_DOWN, POCKET_BUTTON_LEFT, POCKET_BUTTON_RIGHT};
constexpr uint32_t kFace[4] = {POCKET_BUTTON_CIRCLE, POCKET_BUTTON_CROSS, POCKET_BUTTON_TRIANGLE, POCKET_BUTTON_SQUARE};
constexpr SDL_GamepadButtonLabel kFaceLabel[4] = {SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_B,
                                                  SDL_GAMEPAD_BUTTON_LABEL_X, SDL_GAMEPAD_BUTTON_LABEL_Y};
// 刻印の無いパッドは Xbox 配置 (下 = A、右 = B、左 = X、上 = Y)
constexpr SDL_GamepadButton kFaceDefault[4] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST,
                                               SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH};

const char* labelName(SDL_GamepadButtonLabel l) {
    switch (l) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return "×";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return "○";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return "□";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return "△";
    default: return "";
    }
}

} // namespace

void Pads::open(SDL_JoystickID id) {
    for (const Pad& p : pads_)
        if (p.id == id) return;
    SDL_Gamepad* g = SDL_OpenGamepad(id);
    if (!g) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "kzapp: cannot open gamepad: %s", SDL_GetError());
        return;
    }
    Pad p;
    p.pad = g;
    p.id = id;
    std::copy(std::begin(kFaceDefault), std::end(kFaceDefault), p.face);
    // 刻印 A/B/X/Y が付いた位置を探す。PlayStation 型 (×○□△) は × を決定にする (海外の既定。SDL の SOUTH)
    const SDL_GamepadButton positions[4] = {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
                                            SDL_GAMEPAD_BUTTON_NORTH};
    bool found[4] = {};
    for (SDL_GamepadButton pos : positions) {
        const SDL_GamepadButtonLabel l = SDL_GetGamepadButtonLabel(g, pos);
        for (int i = 0; i < 4; ++i)
            if (l == kFaceLabel[i]) {
                p.face[i] = pos;
                found[i] = true;
            }
    }
    if (!(found[0] && found[1])) std::copy(std::begin(kFaceDefault), std::end(kFaceDefault), p.face);
    SDL_Log("kzapp: gamepad \"%s\" (A=%s B=%s)", SDL_GetGamepadName(g), SDL_GetGamepadStringForButton(p.face[0]),
            SDL_GetGamepadStringForButton(p.face[1]));
    pads_.push_back(p);
}

bool Pads::event(const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_GAMEPAD_ADDED:
        open(e.gdevice.which);
        return true;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (auto it = pads_.begin(); it != pads_.end(); ++it)
            if (it->id == e.gdevice.which) {
                SDL_CloseGamepad(it->pad);
                pads_.erase(it);
                return true;
            }
        return false;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (e.key.scancode < SDL_SCANCODE_COUNT) keys_[e.key.scancode] = e.type == SDL_EVENT_KEY_DOWN;
        return false;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        std::fill(std::begin(keys_), std::end(keys_), false);
        return false;
    default:
        return false;
    }
}

uint32_t Pads::raw() const {
    uint32_t b = 0;
    auto key = [&](SDL_Scancode s) { return keys_[s]; };
    if (key(SDL_SCANCODE_UP)) b |= POCKET_BUTTON_UP;
    if (key(SDL_SCANCODE_DOWN)) b |= POCKET_BUTTON_DOWN;
    if (key(SDL_SCANCODE_LEFT)) b |= POCKET_BUTTON_LEFT;
    if (key(SDL_SCANCODE_RIGHT)) b |= POCKET_BUTTON_RIGHT;
    if (key(SDL_SCANCODE_RETURN) || key(SDL_SCANCODE_KP_ENTER) || key(SDL_SCANCODE_Z)) b |= POCKET_BUTTON_CIRCLE;
    if (key(SDL_SCANCODE_ESCAPE) || key(SDL_SCANCODE_X)) b |= POCKET_BUTTON_CROSS;
    if (key(SDL_SCANCODE_SPACE) || key(SDL_SCANCODE_S)) b |= POCKET_BUTTON_TRIANGLE;
    if (key(SDL_SCANCODE_BACKSPACE) || key(SDL_SCANCODE_A)) b |= POCKET_BUTTON_SQUARE;
    if (key(SDL_SCANCODE_Q)) b |= POCKET_BUTTON_LTRIGGER;
    if (key(SDL_SCANCODE_W)) b |= POCKET_BUTTON_RTRIGGER;
    if (key(SDL_SCANCODE_TAB)) b |= POCKET_BUTTON_SELECT;
    if (key(SDL_SCANCODE_F1)) b |= POCKET_BUTTON_START;

    for (const Pad& p : pads_) {
        SDL_Gamepad* g = p.pad;
        auto btn = [&](SDL_GamepadButton x) { return SDL_GetGamepadButton(g, x); };
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_UP)) b |= POCKET_BUTTON_UP;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) b |= POCKET_BUTTON_DOWN;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) b |= POCKET_BUTTON_LEFT;
        if (btn(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) b |= POCKET_BUTTON_RIGHT;
        for (int i = 0; i < 4; ++i)
            if (btn(p.face[i])) b |= kFace[i];
        if (btn(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) b |= POCKET_BUTTON_LTRIGGER;
        if (btn(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) b |= POCKET_BUTTON_RTRIGGER;
        if (btn(SDL_GAMEPAD_BUTTON_BACK)) b |= POCKET_BUTTON_SELECT;
        if (btn(SDL_GAMEPAD_BUTTON_START)) b |= POCKET_BUTTON_START;
        if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTrigger) b |= POCKET_BUTTON_ZL;
        if (SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTrigger) b |= POCKET_BUTTON_ZR;
        const Sint16 lx = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX);
        const Sint16 ly = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY);
        if (lx < -kStick) b |= POCKET_BUTTON_LEFT;
        if (lx > kStick) b |= POCKET_BUTTON_RIGHT;
        if (ly < -kStick) b |= POCKET_BUTTON_UP;
        if (ly > kStick) b |= POCKET_BUTTON_DOWN;
    }
    return b;
}

uint32_t Pads::buttons(uint64_t now) {
    const uint32_t r = raw();
    uint32_t b = r;
    // 方向キーのリピート: 押しっぱなしの間、ときどき 1 フレームだけ離したことにして、次のフレームを押した瞬間にする
    for (int i = 0; i < 4; ++i) {
        const uint32_t bit = kDirs[i];
        if (!(r & bit)) continue;
        if (!(held_ & bit)) {
            heldSince_[i] = now;
            nextRepeat_[i] = now + kRepeatDelay;
        } else if (now >= nextRepeat_[i]) {
            nextRepeat_[i] = now + kRepeatInterval;
            b &= ~bit;
        }
    }
    held_ = r;
    return b;
}

nlohmann::json Pads::describe() const {
    nlohmann::json labels = {{"confirm", "A"}, {"cancel", "B"}, {"x", "X"}, {"y", "Y"}};
    if (!pads_.empty()) {
        SDL_Gamepad* g = pads_.front().pad;
        const char* keys[4] = {"confirm", "cancel", "x", "y"};
        for (int i = 0; i < 4; ++i)
            if (const char* n = labelName(SDL_GetGamepadButtonLabel(g, pads_.front().face[i])); *n) labels[keys[i]] = n;
    }
    return {{"connected", !pads_.empty()},
            {"name", pads_.empty() ? "" : SDL_GetGamepadName(pads_.front().pad)},
            {"labels", labels}};
}

void Pads::closeAll() {
    for (Pad& p : pads_) SDL_CloseGamepad(p.pad);
    pads_.clear();
}

} // namespace kzapp
