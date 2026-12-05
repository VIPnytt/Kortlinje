import { mdiPower, mdiSleep } from "@mdi/js";
import { type Component, createSignal } from "solid-js";
import { Canvas } from "../components/Canvas";
import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { WebSocketWS } from "../extensions/WebSocket";
import { SidebarSection } from "./WebServer";

export const name = "Display";

export const DisplayColumns = 42;
export const DisplayRows = 9;
export const DisplayPixels = DisplayColumns * DisplayRows;

const [getBrightness, setBrightness] = createSignal<number>(0);
const [getFrame, setFrame] = createSignal<boolean[]>();
const [getPower, setPower] = createSignal<boolean>(false);
const [_getSymbolAm, setSymbolAm] = createSignal<boolean>(false);
const [_getSymbolPm, setSymbolPm] = createSignal<boolean>(false);
const [_getSymbolAlarm1, setSymbolAlarm1] = createSignal<boolean>(false);
const [_getSymbolAlarm2, setSymbolAlarm2] = createSignal<boolean>(false);
const [_getSymbolSnooze, setSymbolSnooze] = createSignal<boolean>(false);
const [_getSymbolStatus, setSymbolStatus] = createSignal<boolean>(false);

export const DisplayPower = getPower;
export const DisplayPowerSet = setPower;

export const receiver = (json: { brightness?: number; power?: boolean }) => {
  json?.brightness !== undefined && setBrightness(json.brightness);
  json?.power !== undefined && setPower(json.power);
};

export const receiverBinary = (buffer: ArrayBuffer) => {
  const bytes = new Uint8Array(buffer);
  const getBit = (idx: number) => (bytes[idx >> 3] & (1 << (idx & 7))) !== 0;
  const pixels = new Array<boolean>(DisplayPixels);
  for (let idx = 0; idx < DisplayPixels; ++idx) {
    pixels[idx] = getBit(idx);
  }
  setFrame(pixels);
  setSymbolAm(getBit(DisplayPixels));
  setSymbolPm(getBit(DisplayPixels + 1));
  setSymbolAlarm1(getBit(DisplayPixels + 2));
  setSymbolSnooze(getBit(DisplayPixels + 3));
  setSymbolAlarm2(getBit(DisplayPixels + 4));
  setSymbolStatus(getBit(DisplayPixels + 5));
};

export const MainPreview: Component = () => (
  <div class="bg-contrast-light dark:bg-contrast-dark main">
    <div class="shrink-0 snap-center">
      <Canvas pixels={getFrame() || new Array(DisplayPixels).fill(false)} />
    </div>
  </div>
);

export const MainSleep: Component = () => (
  <div class="main">
    <div class="text-center">
      <h1>
        <Icon path={mdiSleep} />
      </h1>
      <div class="mode-title">Sleeping</div>
    </div>
  </div>
);

export const Sidebar: Component = () => {
  const handleBrightness = (value: number, send: boolean = true) => {
    setBrightness(value);
    if (send) {
      WebSocketWS.send(
        JSON.stringify({
          [name]: {
            brightness: getBrightness(),
          },
        }),
      );
    }
  };

  const handlePower = () => {
    const power = !getPower();
    setPower(power);
    WebSocketWS.send(
      JSON.stringify({
        [name]: {
          power: power,
        },
      }),
    );
  };

  return (
    <SidebarSection title={name}>
      <div class="space-y-3">
        <div class="action grid-cols-[--spacing(12)_1fr]">
          <button
            class={`text-interactive-light dark:text-content-dark ${getPower() ? "bg-positive-light dark:bg-positive-dark hover:bg-negative-alt-light dark:hover:bg-negative-alt-dark" : "bg-negative-light dark:bg-negative-dark hover:bg-positive-alt-light dark:hover:bg-positive-alt-dark"}`}
            onClick={handlePower}
            type="button"
          >
            <Icon path={mdiPower} />
          </button>
          <Tooltip
            text={`Brightness ${
              Math.floor((([1, 2, 4, 10, 11, 12, 13, 14][getBrightness() - 1] - 1) / 13) * 99) + 1
            } %`}
          >
            <input
              class="w-full"
              max="8"
              min="1"
              onInput={(e) => handleBrightness(e.currentTarget.valueAsNumber, false)}
              onKeyUp={() => handleBrightness(getBrightness())}
              onPointerUp={() => handleBrightness(getBrightness())}
              type="range"
              value={getBrightness()}
            />
          </Tooltip>
        </div>
      </div>
    </SidebarSection>
  );
};
