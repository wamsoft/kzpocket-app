// 設定の読み書き (ホストの prefPath の settings.json。オブジェクト 1 つを丸ごと)
import { createSignal, type Accessor } from "solid-js";
import { connectHost } from "./host.ts";

export interface Prefs<T extends object> {
  /** 今の設定 (読み込むまでは既定値) */
  value: Accessor<T>;
  /** 読み込みが終わった */
  loaded: Accessor<boolean>;
  /** 一部を変えて保存する */
  set(patch: Partial<T>): Promise<void>;
}

/** defaults に無い項目は捨て、型の違う値は既定値に戻す */
function merge<T extends object>(defaults: T, stored: Record<string, unknown>): T {
  const out = { ...defaults } as Record<string, unknown>;
  for (const [k, v] of Object.entries(defaults)) {
    if (k in stored && typeof stored[k] === typeof v) out[k] = stored[k];
  }
  return out as T;
}

export function createPrefs<T extends object>(defaults: T): Prefs<T> {
  const host = connectHost();
  const [value, setValue] = createSignal<T>(defaults);
  const [loaded, setLoaded] = createSignal(false);
  host
    .call<Record<string, unknown>>("kzapp.prefs.load")
    .then((stored) => setValue(() => merge(defaults, stored ?? {})))
    .catch((e) => host.log(`prefs: ${e}`))
    .finally(() => setLoaded(true));
  return {
    value,
    loaded,
    async set(patch: Partial<T>) {
      const next = { ...value(), ...patch };
      setValue(() => next);
      await host.call("kzapp.prefs.save", next);
    },
  };
}
