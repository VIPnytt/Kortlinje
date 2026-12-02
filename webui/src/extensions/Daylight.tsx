import { mdiBrightness6, mdiBrightnessAuto, mdiPlay, mdiWeatherSunset } from "@mdi/js";
import { type Component, createSignal, For, Show } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as ExtensionsName } from "../services/Extensions";
import { WebSocketWS } from "./WebSocket";

export const name = "Daylight";

const defaults = {
  day_brightness: 8,
  night_brightness: 1,
};

interface State {
  day_brightness: number;
  enabled: boolean;
  latitude: number;
  longitude: number;
  night_brightness: number;
  paused: boolean;
  ready: boolean;
}

type Level = "day_brightness" | "night_brightness";
type Coordinate = "latitude" | "longitude";

const [getState, setState] = createSignal<State>({
  ...defaults,
  enabled: false,
  latitude: 0,
  longitude: 0,
  paused: false,
  ready: false,
});

export const receiver = (json: Partial<State>) => {
  json && setState({ ...getState(), ...json });
};

const send = (payload: Record<string, boolean | number>) => {
  WebSocketWS.send(
    JSON.stringify({
      [name]: payload,
    }),
  );
};

const handleEnable = () => {
  const enabled = !getState().enabled;
  setState({ ...getState(), enabled });
  send({ enabled });
};

/** An empty brightness field falls back to its default. */
const handleLevel = (key: Level, input: HTMLInputElement) => {
  const value = Number.isFinite(input.valueAsNumber) ? input.valueAsNumber : defaults[key];
  input.value = value.toString();
  send({ [key]: value });
};

/** An empty coordinate field is not sent; the device keeps its current value. */
const handleCoordinate = (key: Coordinate, input: HTMLInputElement) => {
  if (Number.isFinite(input.valueAsNumber)) {
    send({ [key]: input.valueAsNumber });
  } else {
    input.value = getState()[key].toString();
  }
};

const levels: { key: Level; label: string }[] = [
  { key: "night_brightness", label: "Night brightness" },
  { key: "day_brightness", label: "Day brightness" },
];

const coordinates: { key: Coordinate; label: string; limit: number }[] = [
  { key: "latitude", label: "Latitude", limit: 90 },
  { key: "longitude", label: "Longitude", limit: 180 },
];

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiWeatherSunset} />
      {name}
    </a>
    <Tooltip text={getState().enabled ? "Manual control" : "Follow the sun"}>
      <button
        class={`w-full ${getState().enabled ? "action-activated" : "action-deactivated"}`}
        onClick={handleEnable}
        type="button"
      >
        <Icon path={getState().enabled ? mdiBrightnessAuto : mdiBrightness6} />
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
            location.
          </div>
          <button
            class={`mt-3 w-full ${getState().enabled ? "action-activated" : "action-deactivated"}`}
            onClick={handleEnable}
            type="button"
          >
            <Icon class="mr-2" path={getState().enabled ? mdiBrightnessAuto : mdiBrightness6} />
            {getState().enabled ? "enabled" : "disabled"}
          </button>
          <Show when={getState().enabled && getState().paused}>
            <div class="flex items-center gap-3">
              <div class="w-full text-sm">
                Paused after a manual brightness change, until the next dawn or dusk.
              </div>
              <Tooltip text="Resume">
                <button
                  class="action-positive"
                  onClick={() => send({ resume: true })}
                  type="button"
                >
                  <Icon path={mdiPlay} />
                </button>
              </Tooltip>
            </div>
          </Show>
          <div class="hr mt-3" />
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
                  value={getState()[level.key]}
                />
              </div>
            )}
          </For>
          <For each={coordinates}>
            {(coordinate) => (
              <div class="flex items-center gap-3">
                <label class="w-full text-sm" for={`${name}-${coordinate.key}`}>
                  {coordinate.label}
                </label>
                <input
                  class="text-right w-32"
                  id={`${name}-${coordinate.key}`}
                  max={coordinate.limit}
                  min={-coordinate.limit}
                  onChange={(e) => handleCoordinate(coordinate.key, e.currentTarget)}
                  step="0.0001"
                  type="number"
                  value={getState()[coordinate.key]}
                />
              </div>
            )}
          </For>
          <Show when={!getState().ready && getState().latitude === 0 && getState().longitude === 0}>
            <div class="text-sm text-content-alt-light dark:text-content-alt-dark">
              No location set. By default the weather coordinates are used: set{" "}
              <span class="font-mono">latitude</span> and <span class="font-mono">longitude</span>{" "}
              under <span class="font-mono">[weather]</span> in secrets.toml, or enter them above.
            </div>
          </Show>
        </div>
      </div>
    </div>
  </div>
);
