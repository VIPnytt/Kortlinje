import { mdiBrightness6, mdiBrightnessAuto, mdiThemeLightDark } from "@mdi/js";
import { type Component, createSignal } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as ExtensionsName } from "../services/Extensions";
import { WebSocketWS } from "./WebSocket";

export const name = "Photocell";

const [isDetecting, setDetect] = createSignal<boolean>(false);

export const receiver = (json: { detect?: boolean }) => {
  json?.detect !== undefined && setDetect(json.detect);
};

const handleDetect = () => {
  const detecting = !isDetecting();
  setDetect(detecting);
  WebSocketWS.send(
    JSON.stringify({
      [name]: {
        detect: detecting,
      },
    }),
  );
};

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiThemeLightDark} />
      {name}
    </a>
    <Tooltip text={isDetecting() ? "Manual control" : "Adapt to ambient light"}>
      <button
        class={`w-full ${isDetecting() ? "action-activated" : "action-deactivated"}`}
        onClick={handleDetect}
        type="button"
      >
        <Icon path={isDetecting() ? mdiBrightnessAuto : mdiBrightness6} />
      </button>
    </Tooltip>
  </div>
);

export const Link: Component = () => (
  <Tooltip text="Ambient light detection">
    <a class="link" href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiThemeLightDark} />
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
          <h3>Ambient light detection</h3>
          <div class="text-sm">Automatically switches on/off the display.</div>
          <button
            class={`mt-3 w-full ${isDetecting() ? "action-activated" : "action-deactivated"}`}
            onClick={handleDetect}
            type="button"
          >
            <Icon class="mr-2" path={isDetecting() ? mdiBrightnessAuto : mdiBrightness6} />
            {isDetecting() ? "enabled" : "disabled"}
          </button>
        </div>
      </div>
    </div>
  </div>
);
