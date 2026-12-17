# kzpocket-app

SDL3 + [PocketJS](https://github.com/wamsoft/pocketjs) で、パッドで操作する小さなアプリを作るための枠組み。
携帯ゲーム機型の Linux 機 (Retroid Pocket Mini など) を主な対象にしているが、SDL3 が動く PC でも動く。

> **開発中の仮版です。** API はまだ変わります。確かめているのは Linux (Debian trixie arm64 の携帯機) だけです。

- UI は PocketJS (Solid) で書き、`.pkb` にコンパイルする。描画は kzpocket (QuickJS + glyphware) が SDL_Renderer の上で行う
- アプリ本体 (C++) と UI は JSON の RPC でやりとりする (`call` / `emit`)
- パッドの決定・戻るは **刻印** で決める: A と書かれたボタンが決定、B が戻る。
  ボタンの位置 (任天堂配置か Xbox 配置か) によらず、`SDL_GetGamepadButtonLabel` の答えに合わせる
- 画面は論理 480x360 で作り、ウィンドウに合わせて拡大する (縦横比は保ち、余りは黒)
- 画面キーボード (PocketJS の `TextField` / `Osk`)、フォーカス移動、設定の保存を備える

## 作り

```
include/kzpocket_app/app.hpp   アプリ本体の API (kzapp::App)
src/                           ホスト: SDL3 の窓・入力・描画、RPC、設定の保存
host/pocket.host.json          ホストの契約 (論理画面 480x360 など)。host/export/ はここから作る
js/src/                        UI 側: connectHost (RPC)、createPrefs (設定)、Button / TitleBar / Legend
examples/hello/                見本
tools/build_ui.sh              UI を .pkb にコンパイルする
```

### C++ 側

```cpp
kzapp::Options opt;
opt.title = "hello";
opt.app = "hello";                 // 設定の保存先 (SDL_GetPrefPath) の名前
opt.package = "data/hello.pkb";    // 実行ファイルからの相対
kzapp::App app(opt);
app.handle("hello.echo", [](const kzapp::Json& p) { return kzapp::Json{{"text", p["text"]}}; });
app.handleAsync("hello.slow", [](const kzapp::Json& p, kzapp::App::Reply reply) { /* 別スレッドで reply(result, "") */ });
app.emit("hello.clock", {{"seconds", 1}});   // UI へ知らせる
return app.run();
```

`handleAsync` の `reply` はどのスレッドから呼んでもよい。`app.post(fn)` で主スレッドに処理を戻せる。

動画のように毎フレーム変わる絵は、UI が `getOps().uploadTexture(空の RGBA, w, h, 3)` で作った texture の番号を
ホストへ渡し、ホストが `app.updateTexture(handle, w, h, rgba)` で書き換える (画素を JSON で運ばない)。

### UI 側

```tsx
import { connectHost, createPrefs, Button, Legend } from "<kzpocket-app>/js/src/index.ts";
const host = connectHost();
const r = await host.call("hello.echo", { text: "hi" });
host.on("hello.clock", (d) => ...);
const prefs = createPrefs({ name: "" });   // settings.json に保存される
```

組み込みの RPC: `kzapp.quit` / `kzapp.info` / `kzapp.prefs.load` / `kzapp.prefs.save`。

## ビルド

要るもの: CMake、C++17 のコンパイラ、SDL3、nlohmann-json、bun、
PocketJS の checkout (文字計測の口を足した fork) と、その SDK (`pocket-sdk`)、glyphware、kzpocket の source。
既定ではこのリポジトリの隣 (`../pocketjs` `../glyphware` `../kzpocket`) を見て、無ければ GitHub から取る。
使う版は `cmake/pins.cmake` に書いてある。pocket-sdk は `KZAPP_POCKET_SDK_DIR` で渡すか、
渡さなければ PocketJS のソースから作る (bun と cargo が要る)。

```sh
tools/build_ui.sh examples/hello/ui            # UI → examples/hello/ui/dist/hello.pkb
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DKZAPP_POCKET_SDK_DIR=<pocket-sdk>
cmake --build build
build/examples/hello/kzapp_hello
```

ホストの契約 (`host/pocket.host.json`) を変えたら `tools/build_ui.sh --export` で `host/export/` を作り直す。

## 実行時の環境変数

| 変数 | 意味 |
|---|---|
| `KZAPP_FULLSCREEN=1` | 全画面で開く |
| `KZAPP_UI_SCALE` | 拡大率の上限 (PC で大きくなりすぎないように) |
| `KZAPP_FONTS` | 使うフォント (`:` 区切り)。既定は Noto Sans CJK などを探す |

キーボードでも操作できる: 矢印 = 十字キー、Enter / Z = A (決定)、Esc / X = B (戻る)、
Space / S = X、Backspace / A = Y、Q / W = L / R、Tab = Select、F1 = Start。

## ライセンス

MIT
