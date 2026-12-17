#!/bin/sh
# PocketJS の UI を .pkb にコンパイルする (mdyomu の tools/build_ui.sh を元にしたもの)
#
# 使い方: tools/build_ui.sh <UI のフォルダ> [pocketjs の checkout]   (既定: このリポジトリの隣の ../pocketjs)
#   UI のフォルダには pocket.host.config.ts と package.json を置く。.pkb は <UI のフォルダ>/dist/ にできる
# 要るもの: bun、PocketJS (文字計測の口を足した fork: https://github.com/wamsoft/pocketjs の krkrz-text-provider)
#
# tools/build_ui.sh --export [pocketjs]: ホストの契約 (host/pocket.host.json) から host/export/ を作り直す
#   (契約を変えたときだけ。examples/hello/ui の設定を使う)
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
export_only=0
if [ "${1:-}" = "--export" ]; then
    export_only=1
    shift
    ui="$root/examples/hello/ui"
else
    ui=$(cd "${1:?usage: build_ui.sh <ui dir> [pocketjs]}" && pwd)
    shift
fi
pocketjs=$(cd "${1:-$root/../pocketjs}" && pwd)

# 依存を入れ、@pocketjs/framework は PocketJS の checkout をそのまま使う (npm の版は文字計測の口を持たないため)。
# UI のフォルダと、それが取り込む js/ (kzpocket-app の JS 側) の両方に要る (型の検査がファイルの場所から探すため)
prepare() {
    (cd "$1" && bun install --silent)
    fw="$1/node_modules/@pocketjs/framework"
    if [ ! -e "$fw" ]; then
        mkdir -p "$(dirname "$fw")"
        case "$(uname -s)" in
            MINGW*|MSYS*|CYGWIN*) cmd //c mklink //J "$(cygpath -w "$fw")" "$(cygpath -w "$pocketjs")" > /dev/null ;;
            *) ln -s "$pocketjs" "$fw" ;;
        esac
    fi
}
prepare "$root/js"
prepare "$ui"
cd "$ui"

if [ "$export_only" = 1 ]; then
    bun "$pocketjs/tools/pocket.ts" host export --config pocket.host.config.ts --out "$root/host/export"
    exit 0
fi

# 縮めて出す (縮めないと、束ねた JS に checkout のローカルパスがコメントで残り、それが .pkb に入る)
rm -f "$ui"/dist/*.pkb
POCKETJS_MINIFY=1 bun "$pocketjs/tools/pocket.ts" compile --config pocket.host.config.ts
built=$(ls "$ui"/dist/*.pkb 2>/dev/null | head -n 1)
if [ -z "$built" ]; then
    echo "no .pkb produced in $ui/dist" >&2
    exit 1
fi
echo "wrote $built"
