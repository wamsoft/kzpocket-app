// kzpocket-app の見本: RPC (同期 / 非同期)、ホストからのイベント、設定の保存、画面キーボード
#include <kzpocket_app/app.hpp>

#include <SDL3/SDL.h>

#include <chrono>
#include <thread>

int main(int, char**) {
    kzapp::Options opt;
    opt.title = "kzpocket-app hello";
    opt.app = "hello";
    opt.package = "data/hello.pkb";
    kzapp::App app(opt);

    // 同期: 受け取った文字をそのまま返す
    app.handle("hello.echo", [](const kzapp::Json& p) {
        return kzapp::Json{{"text", p.value("text", "")}, {"length", p.value("text", "").size()}};
    });

    // 非同期: 別スレッドで 1 秒待ってから返す (重い処理の見本)
    app.handleAsync("hello.slow", [](const kzapp::Json& p, kzapp::App::Reply reply) {
        const int ms = p.value("ms", 1000);
        std::thread([ms, reply] {
            std::this_thread::sleep_for(std::chrono::milliseconds(ms));
            reply(kzapp::Json{{"waited", ms}}, "");
        }).detach();
    });

    // ホストからのイベント: 1 秒ごとに時刻
    uint64_t last = 0;
    app.onFrame([&] {
        const uint64_t now = SDL_GetTicks() / 1000;
        if (now != last) {
            last = now;
            app.emit("hello.clock", {{"seconds", now}});
        }
    });

    return app.run();
}
