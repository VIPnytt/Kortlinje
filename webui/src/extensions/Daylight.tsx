import { mdiBrightness6, mdiBrightnessAuto, mdiWeatherSunset } from "@mdi/js";
import { type Component, createSignal, For } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as ExtensionsName } from "../services/Extensions";
import { WebSocketWS } from "./WebSocket";

export const name = "Daylight";

const defaults = {
  day_brightness: 8,
  night_brightness: 1,
};

type Level = keyof typeof defaults;

const [isEnabled, setEnabled] = createSignal<boolean>(false);
const [getLevels, setLevels] = createSignal<Record<Level, number>>({ ...defaults });

export const receiver = (json: { enabled?: boolean } & Partial<Record<Level, number>>) => {
  json?.enabled !== undefined && setEnabled(json.enabled);
  setLevels({
    day_brightness: json?.day_brightness ?? getLevels().day_brightness,
    night_brightness: json?.night_brightness ?? getLevels().night_brightness,
  });
};

const send = (payload: Record<string, boolean | number>) => {
  WebSocketWS.send(
    JSON.stringify({
      [name]: payload,
    }),
  );
};

const handleEnable = () => {
  const enabled = !isEnabled();
  setEnabled(enabled);
  send({ enabled });
};

/** An empty field falls back to its default. */
const handleLevel = (key: Level, input: HTMLInputElement) => {
  const value = Number.isFinite(input.valueAsNumber) ? input.valueAsNumber : defaults[key];
  input.value = value.toString();
  send({ [key]: value });
};

const levels: { key: Level; label: string }[] = [
  { key: "night_brightness", label: "Night brightness" },
  { key: "day_brightness", label: "Day brightness" },
];

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiWeatherSunset} />
      {name}
    </a>
    <Tooltip text={isEnabled() ? "Manual control" : "Follow the sun"}>
      <button
        class={`w-full ${isEnabled() ? "action-activated" : "action-deactivated"}`}
        onClick={handleEnable}
        type="button"
      >
        <Icon path={isEnabled() ? mdiBrightnessAuto : mdiBrightness6} />
      </button>
    </Tooltip>
  </div>
);

export const Link: Component = () => (
  <Tooltip text="Day and night brightness">
    <a class="link" href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiWeatherSunset} />
      {name}
    </a>
  </Tooltip>
);

export const MainThird: Component = () => (
  <div class="main">
    <div class="space-y-3 p-5">
      <h2>{name}</h2>
      <div class="box">
        <div class="space-y-3">
          <h3>Day and night brightness</h3>
          <div class="text-sm">
            Dims the display at night and brightens it during the day, following the sun at your
            location. Adjusting the brightness manually turns this off.
          </div>
          <button
            class={`mt-3 w-full ${isEnabled() ? "action-activated" : "action-deactivated"}`}
            onClick={handleEnable}
            type="button"
          >
            <Icon class="mr-2" path={isEnabled() ? mdiBrightnessAuto : mdiBrightness6} />
            {isEnabled() ? "enabled" : "disabled"}
          </button>
          <For each={levels}>
            {(level) => (
              <div class="flex items-center gap-3">
                <label class="w-full text-sm" for={`${name}-${level.key}`}>
                  {level.label}
                </label>
                <input
                  class="text-right w-24"
                  id={`${name}-${level.key}`}
                  max="8"
                  min="1"
                  onChange={(e) => handleLevel(level.key, e.currentTarget)}
                  placeholder={defaults[level.key].toString()}
                  step="1"
                  type="number"
                  value={getLevels()[level.key]}
                />
              </div>
            )}
          </For>
        </div>
      </div>
    </div>
  </div>
);
