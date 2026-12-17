// 画面の部品 (パッドで操作する前提。フォーカスは PocketJS の Focusable / FocusScope のまま使う)
import { For, Show, type JSX } from "solid-js";
import { Focusable, Text, View } from "@pocketjs/framework/solid/components";
import { connectHost } from "./host.ts";

/** 色 (暗い配色 1 つ。テーマは後で足す) */
export const theme = {
  bg: "#11161d",
  panel: "#1a222c",
  line: "#2a3644",
  text: "#e6edf3",
  dim: "#8b98a5",
  accent: "#4aa3ff",
};

/** 押せる項目。A (決定) か、タップ / クリックで onPress */
export function Button(props: { label: string; onPress: () => void; hint?: string; class?: string }): JSX.Element {
  return (
    <Focusable
      onPress={props.onPress}
      class={
        props.class ??
        "flex-row items-center justify-between px-3 py-2 rounded-md bg-[#1a222c] border-[#2a3644] focus:border-[#4aa3ff] focus:bg-[#1f3044] active:bg-[#27405c]"
      }
    >
      <Text class="text-sm text-[#e6edf3]">{props.label}</Text>
      <Show when={props.hint}>
        <Text class="text-xs text-[#8b98a5]">{props.hint}</Text>
      </Show>
    </Focusable>
  );
}

/** 画面上の帯 (題名) */
export function TitleBar(props: { title: string; right?: string }): JSX.Element {
  return (
    <View class="flex-row items-center justify-between px-3 h-[28px] bg-[#1a222c]">
      <Text class="text-sm text-[#e6edf3]">{props.title}</Text>
      <Show when={props.right}>
        <Text class="text-xs text-[#8b98a5]">{props.right}</Text>
      </Show>
    </View>
  );
}

export type LegendItem = { button: "confirm" | "cancel" | "x" | "y" | string; label: string };

/** 画面下のボタンの説明。ボタンの文字はパッドの刻印 (A / B …) で出す */
export function Legend(props: { items: LegendItem[] }): JSX.Element {
  const host = connectHost();
  const glyph = (b: string) => {
    const labels = host.view().pad.labels as Record<string, string>;
    return labels[b] ?? b;
  };
  return (
    <View class="flex-row items-center justify-end gap-3 px-3 h-[24px] bg-[#1a222c]">
      <For each={props.items}>
        {(item: LegendItem) => (
          <View class="flex-row items-center gap-1">
            <View class="items-center justify-center w-[16px] h-[16px] rounded-full bg-[#e6edf3]">
              <Text class="text-xs text-[#11161d]">{glyph(item.button)}</Text>
            </View>
            <Text class="text-xs text-[#e6edf3]">{item.label}</Text>
          </View>
        )}
      </For>
    </View>
  );
}
