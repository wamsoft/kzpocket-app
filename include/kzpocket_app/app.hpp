// kzpocket-app: PocketJS (kzpocket) の UI で作るアプリのための、小さな SDL3 のホスト
//
// App 1 つが、窓・描画・PocketJS の UI (.pkb 1 つ)・メインループを持つ。UI へは次を渡す:
//   - パッドとキーボードのボタン (決定は A、戻るは B (SDL のボタンの名前で決める)。方向キーは押しっぱなしでリピート、左スティックも方向キー)
//   - ポインタ (マウスかタッチ) とホイール
// UI の論理画面は 480x360 (host/pocket.host.json) で、窓に収まる最大の倍率で拡大する (余りは黒の帯)。
// 携帯機の 4:3 の画面 (Retroid Pocket Mini 1280x960、RG353M 640x480) ではぴったり収まり、UI の 1 px がおよそ
// 0.15 mm になる。PocketJS の部品 (PSP の 480x272 向け) が、そのまま手に持って読める大きさになる。
//
// アプリと UI は "pocket.overlay" の上の RPC とイベントでやりとりする:
//   - UI は handle() / handleAsync() で登録したメソッドを呼び、結果を受け取る
//   - ホストは emit() でイベントを送る
// JS の側は TypeScript のパッケージ (js/) にある。
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace kzapp {

using Json = nlohmann::json;

struct Options {
    std::string title = "kzpocket-app";   ///< 窓の題名
    std::string org = "kzpocket-app";     ///< SDL_GetPrefPath の組織名
    std::string app = "app";              ///< SDL_GetPrefPath のアプリ名 (設定はそこに置く)
    std::string package;                  ///< UI (.pkb)。相対パスは実行ファイルのフォルダから
    std::vector<std::string> fonts;       ///< UI のフォント (先頭が主、残りはフォールバック)。空ならシステムの既定
    int width = 960, height = 720;        ///< 窓のときの大きさ (ポイント)
    bool fullscreen = false;              ///< 全画面で始める (KZAPP_FULLSCREEN=1 でも)
    float uiScale = 0.0f;                 ///< 倍率の上限 (KZAPP_UI_SCALE でも)。0 なら窓に収まるだけ
};

class App {
public:
    explicit App(Options options);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /// 非同期の結果: result か、空でない error のどちらか
    using Reply = std::function<void(Json result, std::string error)>;
    /// 同期のメソッド: 結果を返す。std::exception を投げるとエラーになる。メインスレッドで動く
    using Handler = std::function<Json(const Json& params)>;
    /// 非同期のメソッド: reply を 1 回呼ぶ。どのスレッドからでもよい (メインスレッドへ移して送る)
    using AsyncHandler = std::function<void(const Json& params, Reply reply)>;

    void handle(const std::string& method, Handler handler);
    void handleAsync(const std::string& method, AsyncHandler handler);

    /// UI へイベントを送る (どのスレッドからでもよい)
    void emit(const std::string& name, const Json& data = Json::object());
    /// 次のフレームの前に、メインスレッドで fn を動かす (どのスレッドからでもよい)
    void post(std::function<void()> fn);
    /// 毎フレーム、UI を進める前にメインスレッドで呼ぶ
    void onFrame(std::function<void()> fn);

    /// 今のフレームの後で run() を抜ける (どのスレッドからでもよい)
    void quit();
    /// 窓を開いて、quit まで回す。プロセスの終了コードを返す
    int run();

    /// 窓の画素 / UI の px
    float uiScale() const;
    /// 設定などを置くフォルダ (末尾は区切り文字)
    const std::string& prefPath() const;

    /// UI が作った RGBA の texture (JS の ui.uploadTexture(buf, w, h, 3) の番号) を丸ごと書き換える。
    /// 動画のコマのように、画素を JS へ渡さずに絵を変えたいときに使う。大きさは作ったときと同じであること。
    /// メインスレッドで、post / onFrame の中から呼ぶ。失敗 (古い番号・大きさ違い) なら false
    bool updateTexture(int32_t handle, int width, int height, const uint8_t* rgba);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace kzapp
