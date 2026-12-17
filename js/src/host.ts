// ホスト (C++ の kzapp::App) とのやりとり
//
// "pocket.overlay" の上に次を載せる (どれも overlay の state に包む。connectOverlay が state しか通さないため):
//   ホスト → UI: {k:"view", w, h, scale, pad} / {k:"event", name, data} / {k:"reply", id, result | error}
//   UI → ホスト: {k:"ready"} / {k:"call", id, method, params} / {k:"log", text}
import { createSignal, type Accessor } from "solid-js";
import { connectOverlay } from "@pocketjs/framework/overlay-host";

/** パッドのボタンの刻印 (決定 = A、戻る = B が普通。PlayStation 型なら ×○ など) */
export type PadLabels = { confirm: string; cancel: string; x: string; y: string };
export type PadInfo = { connected: boolean; name: string; labels: PadLabels };

/** 画面: w, h は UI の px (= dp)。scale は画面の px / UI の px */
export type View = { w: number; h: number; scale: number; pad: PadInfo };

type Incoming =
  | ({ k: "view" } & View)
  | { k: "event"; name: string; data: unknown }
  | { k: "reply"; id: number; result?: unknown; error?: string };

type Outgoing =
  | { k: "ready" }
  | { k: "call"; id: number; method: string; params: unknown }
  | { k: "log"; text: string };

export class RpcError extends Error {}

export interface Host {
  /** 画面の大きさとパッドの情報 (変わると更新される) */
  view: Accessor<View>;
  /** ホストのメソッドを呼ぶ */
  call<T = unknown>(method: string, params?: unknown): Promise<T>;
  /** ホストからのイベントを受ける。戻り値で受けるのをやめる */
  on<T = unknown>(name: string, handler: (data: T) => void): () => void;
  /** ホストのログへ出す */
  log(text: string): void;
  /** アプリを終える */
  quit(): void;
}

const DEFAULT_VIEW: View = {
  w: 480,
  h: 360,
  scale: 1,
  pad: { connected: false, name: "", labels: { confirm: "A", cancel: "B", x: "X", y: "Y" } },
};

let current: Host | null = null;

/** ホストにつなぐ (何度呼んでも同じものを返す) */
export function connectHost(): Host {
  if (current) return current;
  const [view, setView] = createSignal<View>(DEFAULT_VIEW);
  const pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void }>();
  const listeners = new Map<string, Set<(data: unknown) => void>>();
  let nextId = 1;

  const overlay = connectOverlay<Incoming, Outgoing>((m) => {
    switch (m.k) {
      case "view":
        setView({ w: m.w, h: m.h, scale: m.scale, pad: m.pad });
        break;
      case "event":
        listeners.get(m.name)?.forEach((fn) => fn(m.data));
        break;
      case "reply": {
        const p = pending.get(m.id);
        if (!p) break;
        pending.delete(m.id);
        if (m.error !== undefined) p.reject(new RpcError(m.error));
        else p.resolve(m.result);
        break;
      }
    }
  });

  current = {
    view,
    call<T>(method: string, params: unknown = {}): Promise<T> {
      const id = nextId++;
      return new Promise<T>((resolve, reject) => {
        pending.set(id, { resolve: resolve as (v: unknown) => void, reject });
        overlay.send({ k: "call", id, method, params });
      });
    },
    on<T>(name: string, handler: (data: T) => void) {
      let set = listeners.get(name);
      if (!set) listeners.set(name, (set = new Set()));
      const fn = handler as (data: unknown) => void;
      set.add(fn);
      return () => set!.delete(fn);
    },
    log(text: string) {
      overlay.send({ k: "log", text });
    },
    quit() {
      overlay.send({ k: "call", id: nextId++, method: "kzapp.quit", params: {} });
    },
  };
  overlay.send({ k: "ready" });
  return current;
}
