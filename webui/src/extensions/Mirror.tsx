import { mdiBroadcast, mdiBroadcastOff, mdiMirrorRectangle } from "@mdi/js";
import { type Component, createSignal } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as StreamName } from "../modes/Stream";
import { name as ExtensionsName } from "../services/Extensions";
import { ModesMode } from "../services/Modes";
import { WebSocketWS } from "./WebSocket";

export const name = "Mirror";

const [isStreaming, setStream] = createSignal<boolean>(false);

export const receiver = (json: { stream?: boolean }) => {
  json?.stream !== undefined && setStream(json.stream);
};

const handleStream = () => {
  const streaming = !isStreaming();
  setStream(streaming);
  WebSocketWS.send(
    JSON.stringify({
      [name]: {
        stream: streaming,
      },
    }),
  );
};

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiMirrorRectangle} />
      {name}
    </a>
    <Tooltip text={`${isStreaming() ? "Stop" : "Start"} ${name.toLowerCase()}ing to other devices`}>
      <button
        class={`w-full ${isStreaming() ? "action-activated" : "action-deactivated"}`}
        disabled={!isStreaming() && ModesMode() === StreamName}
        onClick={handleStream}
        type="button"
      >
        <Icon path={isStreaming() ? mdiBroadcast : mdiBroadcastOff} />
      </button>
    </Tooltip>
  </div>
);

export const Link: Component = () => (
  <Tooltip text={`Display ${name.toLowerCase()}ing`}>
    <a class="link" href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiMirrorRectangle} />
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
          <div class="text-sm">
            Stream to other devices using <span class="italic">Distributed Display Protocol</span>.
          </div>
          <button
            class={`mt-3 w-full ${isStreaming() ? "action-activated" : "action-deactivated"}`}
            disabled={!isStreaming() && ModesMode() === StreamName}
            onClick={handleStream}
            type="button"
          >
            <Icon class="mr-2" path={isStreaming() ? mdiBroadcast : mdiBroadcastOff} />
            {isStreaming() ? `${name.toLowerCase()}ing` : name.toLowerCase()}
          </button>
        </div>
      </div>
    </div>
  </div>
);
