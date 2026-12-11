import { mdiBrightness6, mdiBrightnessAuto, mdiWeatherSunset } from "@mdi/js";
import { type Component, createSignal } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as ExtensionsName } from "../services/Extensions";
import { WebSocketWS } from "./WebSocket";

export const name = "Daylight";

const [isEnabled, setEnabled] = createSignal<boolean>(false);

export const receiver = (json: { enabled?: boolean }) => {
  json?.enabled !== undefined && setEnabled(json.enabled);
};

const handleEnable = () => {
  const enabled = !isEnabled();
  setEnabled(enabled);
  WebSocketWS.send(
    JSON.stringify({
      [name]: {
        enabled: enabled,
      },
    }),
  );
};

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
            Dims the display at night and brightens it during the day, following the sun.
          </div>
          <button
            class={`mt-3 w-full ${isEnabled() ? "action-activated" : "action-deactivated"}`}
            onClick={handleEnable}
            type="button"
          >
            <Icon class="mr-2" path={isEnabled() ? mdiBrightnessAuto : mdiBrightness6} />
            {isEnabled() ? "enabled" : "disabled"}
          </button>
        </div>
      </div>
    </div>
  </div>
);
