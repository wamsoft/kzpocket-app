#include "kzpocket_app/app.hpp"

#include <kzpocket/GlyphwareTextSource.h>
#include <kzpocket/PocketGpu.h>
#include <kzpocket/PocketView.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>

#include "pad.hpp"
#include "pocket_profile.h"
#include "sdl_mesh2d.hpp"

namespace fs = std::filesystem;

namespace kzapp {
namespace {

void pocketLog(int level, const char* message) {
    if (level <= 1) SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "pocket: %s", message);
    else SDL_Log("pocket: %s", message);
}

bool loadFile(const std::string& path, std::vector<uint8_t>& out) {
    size_t size = 0;
    void* data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;
    out.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    SDL_free(data);
    return true;
}

const char* env(const char* name) {
    const char* v = SDL_getenv(name);
    return v && *v ? v : nullptr;
}

float envFloat(const char* name) {
    const char* v = env(name);
    if (!v) return 0.0f;
    const float f = std::strtof(v, nullptr);
    return std::isfinite(f) && f > 0.0f ? f : 0.0f;
}

/// 実行ファイルのフォルダから見たパス (絶対パスはそのまま)
std::string fromBase(const std::string& path) {
    fs::path p = fs::u8path(path);
    if (p.is_absolute()) return path;
    if (const char* base = SDL_GetBasePath()) return (fs::u8path(base) / p).u8string();
    return path;
}

/// UI のフォントの既定 (あるものだけ使う。KZAPP_FONTS に ':' 区切りで書くとそれが先)
std::vector<std::string> defaultFonts() {
    std::vector<std::string> list;
    if (const char* v = env("KZAPP_FONTS")) {
        std::stringstream ss(v);
        std::string item;
        while (std::getline(ss, item, ':'))
            if (!item.empty()) list.push_back(item);
    }
    for (const char* f : {
             "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
             "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
             "C:/Windows/Fonts/YuGothM.ttc",
             "C:/Windows/Fonts/meiryo.ttc",
             "C:/Windows/Fonts/seguisym.ttf",
             "/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc",
             "/System/Library/Fonts/Apple Symbols.ttf",
         })
        list.push_back(f);
    return list;
}

} // namespace

struct App::Impl {
    Options opt;
    std::string prefDir;

    SDL_Window* win = nullptr;
    SDL_Renderer* ren = nullptr;
    std::unique_ptr<kzpocket::GlyphwareTextSource> text;
    std::unique_ptr<kzpocket::PocketView> view;

    Pads pads;

    // 大きさ
    int pixelW = 0, pixelH = 0;   // 窓の画素
    float density = 1.0f;         // 窓の画素 / ポイント
    float scale = 1.0f;           // 窓の画素 / UI の px
    float originX = 0.0f, originY = 0.0f;   // UI の左上 (窓の画素)
    int uiW = 0, uiH = 0;         // UI の論理 px (契約の大きさ)

    // ポインタ (UI の px)
    float pointerX = -1.0f, pointerY = -1.0f;
    bool pointerDown = false;

    // UI とのやりとり
    bool ready = false;              // UI が {"k":"ready"} を送ってきた
    std::string lastView;
    std::map<std::string, Handler> handlers;
    std::map<std::string, AsyncHandler> asyncHandlers;
    std::vector<std::function<void()>> frameHooks;

    std::mutex mutex;                          // 以下はどのスレッドからも触る
    std::deque<std::function<void()>> posted;
    std::deque<std::string> outgoing;          // ready までためておく UI 宛ての行
    std::atomic<bool> running{false};

    explicit Impl(Options o) : opt(std::move(o)) {
        if (char* p = SDL_GetPrefPath(opt.org.c_str(), opt.app.c_str())) {
            prefDir = p;
            SDL_free(p);
        }
    }

    // ---------------------------------------------------------------- UI への送信

    /// UI へ 1 通 (overlay の state に包む。connectOverlay は state と pointer しか通さないため)
    void sendLine(const Json& value) {
        std::string line = Json{{"type", "state"}, {"value", value}}.dump();
        std::lock_guard<std::mutex> lock(mutex);
        outgoing.push_back(std::move(line));
    }

    void flushOutgoing() {
        if (!ready) return;
        std::deque<std::string> lines;
        {
            std::lock_guard<std::mutex> lock(mutex);
            lines.swap(outgoing);
        }
        for (const auto& l : lines) view->Post(l);
    }

    void sendView() {
        Json v = {{"k", "view"}, {"w", uiW}, {"h", uiH}, {"scale", scale}, {"pad", pads.describe()}};
        std::string s = v.dump();
        if (s == lastView) return;
        lastView = s;
        sendLine(v);
    }

    void reply(int64_t id, Json result, const std::string& error) {
        Json m = {{"k", "reply"}, {"id", id}};
        if (error.empty()) m["result"] = std::move(result);
        else m["error"] = error;
        sendLine(m);
    }

    // ---------------------------------------------------------------- UI からの受信

    void receive() {
        std::string line;
        while (view->Receive(line)) {
            Json j = Json::parse(line, nullptr, false);
            if (j.is_discarded() || !j.is_object()) {
                SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "kzapp: bad message from UI: %s", line.c_str());
                continue;
            }
            const std::string k = j.value("k", "");
            if (k == "ready") {
                ready = true;
                lastView.clear();
                sendView();
            } else if (k == "call") {
                call(j.value("id", int64_t(0)), j.value("method", ""), j.contains("params") ? j["params"] : Json::object());
            } else if (k == "log") {
                SDL_Log("ui: %s", j.value("text", "").c_str());
            }
        }
    }

    void call(int64_t id, const std::string& method, const Json& params) {
        if (auto it = handlers.find(method); it != handlers.end()) {
            try {
                reply(id, it->second(params), "");
            } catch (const std::exception& e) {
                reply(id, nullptr, e.what()[0] ? e.what() : "error");
            }
            return;
        }
        if (auto it = asyncHandlers.find(method); it != asyncHandlers.end()) {
            auto done = std::make_shared<std::atomic<bool>>(false);
            Reply r = [this, id, done](Json result, std::string error) {
                if (done->exchange(true)) return;   // 2 回目以降は捨てる
                reply(id, std::move(result), error);
            };
            try {
                it->second(params, r);
            } catch (const std::exception& e) {
                r(nullptr, e.what()[0] ? e.what() : "error");
            }
            return;
        }
        reply(id, nullptr, "unknown method: " + method);
    }

    // ---------------------------------------------------------------- 組み込みのメソッド

    void builtins() {
        handlers["kzapp.quit"] = [this](const Json&) {
            running = false;
            return Json(nullptr);
        };
        handlers["kzapp.info"] = [this](const Json&) {
            return Json{{"platform", SDL_GetPlatform()}, {"scale", scale}, {"prefPath", prefDir}, {"pad", pads.describe()}};
        };
        // 設定: prefPath の settings.json (オブジェクト 1 つ) を丸ごと読み書きする
        handlers["kzapp.prefs.load"] = [this](const Json&) {
            std::ifstream in(fs::u8path(prefDir + "settings.json"));
            if (!in) return Json::object();
            Json j = Json::parse(in, nullptr, false);
            return j.is_object() ? j : Json::object();
        };
        handlers["kzapp.prefs.save"] = [this](const Json& params) {
            if (!params.is_object()) throw std::runtime_error("settings must be an object");
            const fs::path dst = fs::u8path(prefDir + "settings.json");
            const fs::path tmp = fs::u8path(prefDir + "settings.json.tmp");
            {
                std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
                if (!out) throw std::runtime_error("cannot write " + tmp.u8string());
                out << params.dump(2) << "\n";
            }
            std::error_code ec;
            fs::rename(tmp, dst, ec);
            if (ec) throw std::runtime_error("cannot write " + dst.u8string() + ": " + ec.message());
            return Json(nullptr);
        };
    }

    // ---------------------------------------------------------------- 窓

    void open() {
        SDL_SetHint(SDL_HINT_APP_NAME, opt.title.c_str());
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            throw std::runtime_error(std::string("SDL_Init: ") + SDL_GetError());
        SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        const char* fsEnv = env("KZAPP_FULLSCREEN");
        if (opt.fullscreen || (fsEnv && std::string(fsEnv) != "0")) flags |= SDL_WINDOW_FULLSCREEN;
        win = SDL_CreateWindow(opt.title.c_str(), opt.width, opt.height, flags);
        if (!win) throw std::runtime_error(std::string("SDL_CreateWindow: ") + SDL_GetError());
        ren = SDL_CreateRenderer(win, nullptr);
        if (!ren) throw std::runtime_error(std::string("SDL_CreateRenderer: ") + SDL_GetError());
        SDL_SetRenderVSync(ren, 1);
        SDL_Log("kzapp: renderer %s", SDL_GetRendererName(ren));

        std::vector<uint8_t> package;
        const std::string pkb = fromBase(opt.package);
        if (!loadFile(pkb, package)) throw std::runtime_error("cannot read UI package: " + pkb);
        std::vector<std::shared_ptr<glyphware::Face>> faces;
        for (const std::string& path : opt.fonts.empty() ? defaultFonts() : opt.fonts) {
            std::vector<uint8_t> bytes;
            if (!loadFile(path, bytes)) continue;
            if (auto face = kzpocket::GlyphwareTextSource::OpenFace(std::move(bytes), path)) faces.push_back(face);
        }
        if (faces.empty()) throw std::runtime_error("no usable UI font (set KZAPP_FONTS)");
        kzpocket::SetLogFunc(&pocketLog);
        text = std::make_unique<kzpocket::GlyphwareTextSource>(std::move(faces));
        view = std::make_unique<kzpocket::PocketView>(KZPOCKET_PROFILE(pocket_profile), text.get(), std::move(package),
                                                      kzpocket::PocketView::FlushFunc{}, sdlMesh2DApi(ren));
        view->SetTransparent(true);   // 背景はホストが塗り、UI は根の箱に自分の色を塗る
        updateSize();
    }

    void close() {
        view.reset();   // UI のテクスチャを renderer より先に捨てる
        text.reset();
        pads.closeAll();
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        ren = nullptr;
        win = nullptr;
        SDL_Quit();
    }

    /// 論理画面 (契約の大きさ) を窓に収まる最大の倍率で拡大し、余りは上下か左右に均等に空ける
    void updateSize() {
        SDL_GetWindowSizeInPixels(win, &pixelW, &pixelH);
        density = SDL_GetWindowPixelDensity(win);
        if (density <= 0.0f) density = 1.0f;
        uiW = static_cast<int>(view->Width());
        uiH = static_cast<int>(view->Height());
        scale = std::min(float(pixelW) / uiW, float(pixelH) / uiH);
        if (const float s = opt.uiScale > 0.0f ? opt.uiScale : envFloat("KZAPP_UI_SCALE"); s > 0.0f) scale = std::min(scale, s);
        if (scale <= 0.0f) scale = 1.0f;
        originX = std::floor((pixelW - uiW * scale) / 2.0f);
        originY = std::floor((pixelH - uiH * scale) / 2.0f);
        sendView();
    }

    float toUiX(float points) const { return (points * density - originX) / scale; }
    float toUiY(float points) const { return (points * density - originY) / scale; }

    // ---------------------------------------------------------------- ループ

    void event(const SDL_Event& e) {
        switch (e.type) {
        case SDL_EVENT_QUIT: running = false; break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        case SDL_EVENT_WINDOW_RESIZED:
        case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED: updateSize(); break;
        case SDL_EVENT_WINDOW_MOUSE_LEAVE:
            if (!pointerDown) pointerX = pointerY = -1.0f;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            pointerX = toUiX(e.motion.x);
            pointerY = toUiY(e.motion.y);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (e.button.button != SDL_BUTTON_LEFT) break;
            pointerX = toUiX(e.button.x);
            pointerY = toUiY(e.button.y);
            pointerDown = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            view->AddScroll(-e.wheel.x * 40.0f, -e.wheel.y * 40.0f);
            break;
        default:
            if (pads.event(e)) sendView();   // パッドの抜き差し (刻印が変わる)
            break;
        }
    }

    void runPosted() {
        std::deque<std::function<void()>> jobs;
        {
            std::lock_guard<std::mutex> lock(mutex);
            jobs.swap(posted);
        }
        for (auto& j : jobs) j();
    }

    int loop() {
        running = true;
        while (running) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) event(e);
            runPosted();
            for (auto& f : frameHooks) f();
            flushOutgoing();
            view->SetButtons(pads.buttons(SDL_GetTicks()));
            view->SetPointer(pointerX, pointerY, pointerDown);
            if (!view->Tick()) {
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "kzapp: the UI stopped");
                return 1;
            }
            receive();
            flushOutgoing();
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
            SDL_RenderClear(ren);
            view->DrawGpu(originX, originY, scale);
            SDL_RenderPresent(ren);
        }
        return 0;
    }
};

App::App(Options options) : impl_(std::make_unique<Impl>(std::move(options))) { impl_->builtins(); }

App::~App() = default;

void App::handle(const std::string& method, Handler handler) { impl_->handlers[method] = std::move(handler); }

void App::handleAsync(const std::string& method, AsyncHandler handler) {
    impl_->asyncHandlers[method] = std::move(handler);
}

void App::emit(const std::string& name, const Json& data) {
    impl_->sendLine(Json{{"k", "event"}, {"name", name}, {"data", data}});
}

void App::post(std::function<void()> fn) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    impl_->posted.push_back(std::move(fn));
}

void App::onFrame(std::function<void()> fn) { impl_->frameHooks.push_back(std::move(fn)); }

void App::quit() { impl_->running = false; }

int App::run() {
    int code = 1;
    try {
        impl_->open();
        code = impl_->loop();
    } catch (const std::exception& e) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "kzapp: %s", e.what());
        code = 1;
    }
    impl_->close();
    return code;
}

float App::uiScale() const { return impl_->scale; }

const std::string& App::prefPath() const { return impl_->prefDir; }

bool App::updateTexture(int32_t handle, int width, int height, const uint8_t* rgba) {
    if (!impl_->view || width <= 0 || height <= 0) return false;
    return impl_->view->UpdateTexture(handle, 0, 0, static_cast<uint32_t>(width), static_cast<uint32_t>(height), rgba,
                                      static_cast<size_t>(width) * height * 4);
}

} // namespace kzapp
