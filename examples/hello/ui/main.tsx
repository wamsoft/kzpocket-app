// kzpocket-app の見本の UI: パッドだけで、RPC・イベント・設定・画面キーボードを試す
import { createSignal } from "solid-js";
import { mount } from "@pocketjs/framework/solid";
import { FocusScope, Text, View } from "@pocketjs/framework/solid/components";
import { BTN } from "@pocketjs/framework/input";
import { onButtonPress } from "@pocketjs/framework/lifecycle";
import { TextField } from "@pocketjs/framework/osk";
import { Button, connectHost, createPrefs, Legend, TitleBar } from "../../../js/src/index.ts";

function App() {
  const host = connectHost();
  const prefs = createPrefs({ name: "", count: 0 });
  const [status, setStatus] = createSignal("A で決定、B で戻る");
  const [clock, setClock] = createSignal(0);
  host.on<{ seconds: number }>("hello.clock", (d) => setClock(d.seconds));

  onButtonPress(BTN.CROSS, () => setStatus("B が押された"));

  const echo = async () => {
    const r = await host.call<{ text: string; length: number }>("hello.echo", { text: prefs.value().name || "hello" });
    setStatus(`echo: ${r.text} (${r.length} bytes)`);
  };
  const slow = async () => {
    setStatus("1 秒待っています…");
    const r = await host.call<{ waited: number }>("hello.slow", { ms: 1000 });
    setStatus(`${r.waited} ms 待った`);
  };
  const count = async () => {
    const n = prefs.value().count + 1;
    await prefs.set({ count: n });
    setStatus(`保存した: count = ${n}`);
  };

  return (
    <View class="flex-col w-[480px] h-[360px] bg-[#11161d]">
      <TitleBar title="kzpocket-app hello" right={`${clock()} 秒`} />
      <FocusScope class="flex-col flex-1 gap-2 p-3">
        <Text class="text-xs text-[#8b98a5]">名前 (A で画面キーボード)</Text>
        <TextField
          value={() => prefs.value().name}
          onInput={(v) => void prefs.set({ name: v })}
          placeholder="名前を入れる"
        />
        <Button label="echo (同期の RPC)" onPress={echo} />
        <Button label="1 秒待つ (非同期の RPC)" onPress={slow} />
        <Button label="数える (設定に保存)" hint={`${prefs.value().count}`} onPress={count} />
        <Button label="終了" onPress={() => host.quit()} />
        <View class="flex-1" />
        <Text class="text-sm text-[#e6edf3]">{status()}</Text>
        <Text class="text-xs text-[#8b98a5]">
          {`画面 ${host.view().w}x${host.view().h} ×${host.view().scale.toFixed(2)}  パッド: ${host.view().pad.connected ? host.view().pad.name : "なし"}`}
        </Text>
      </FocusScope>
      <Legend
        items={[
          { button: "confirm", label: "決定" },
          { button: "cancel", label: "戻る" },
        ]}
      />
    </View>
  );
}

mount(() => <App />);
