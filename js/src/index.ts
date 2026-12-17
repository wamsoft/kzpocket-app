// kzpocket-app の JS 側。アプリの UI からは相対パスで取り込む (PocketJS のコンパイラが solid-js と
// @pocketjs/framework をどこからでも同じものに解決するので、パッケージとして入れなくてよい)
export { connectHost, RpcError, type Host, type View, type PadInfo, type PadLabels } from "./host.ts";
export { createPrefs, type Prefs } from "./prefs.ts";
export { Button, Legend, TitleBar, theme, type LegendItem } from "./ui.tsx";
