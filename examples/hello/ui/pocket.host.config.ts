import { defineHostConfig } from "@pocketjs/framework/host-config";

// kzpocket-app のホストの契約 (論理画面 480x360) で作る
export default defineHostConfig({
  host: "../../../host/pocket.host.json",
  app: {
    id: "jp.wamsoft.kzpocket-app.hello",
    title: "kzpocket-app hello",
    version: "0.1.0",
    entry: "main.tsx",
    output: "hello",
    framework: "solid",
    viewport: { fixed: { logical: [480, 360], presentation: "native" } },
    features: ["text.glyphs.baked", "input.buttons", "input.pointer", "input.scroll"],
  },
});
