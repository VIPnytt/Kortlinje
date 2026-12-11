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
const [_getSymbolAux, setSymbolAux] = createSignal<boolean>(false);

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
  setSymbolAux(getBit(DisplayPixels + 5));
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
  const BRIGHTNESS_DUTIES = [1, 2, 4, 10, 11, 12, 13, 14] as const;
  const BRIGHTNESS_KEYS = new Set([
    "ArrowLeft",
    "ArrowDown",
    "ArrowRight",
    "ArrowUp",
    "Home",
    "End",
  ]);

  const brightnessDuty = () => BRIGHTNESS_DUTIES[getBrightness() - 1] ?? BRIGHTNESS_DUTIES[0];
  const brightnessPercent = () =>
    Math.round((brightnessDuty() / BRIGHTNESS_DUTIES[BRIGHTNESS_DUTIES.length - 1]) * 100);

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

  const handleBrightnessInput = (e: InputEvent & { currentTarget: HTMLInputElement }) => {
    const level = nearestLevel(e.currentTarget.valueAsNumber);
    e.currentTarget.value = String(BRIGHTNESS_DUTIES[level - 1]);
    handleBrightness(level, false);
  };

  const handleBrightnessKeyDown = (e: KeyboardEvent) => {
    if (!BRIGHTNESS_KEYS.has(e.key)) {
      return;
    }
    e.preventDefault();
    const current = getBrightness() || 1;
    const next =
      e.key === "Home"
        ? 1
        : e.key === "End"
          ? BRIGHTNESS_DUTIES.length
          : Math.min(
              BRIGHTNESS_DUTIES.length,
              Math.max(1, current + (e.key === "ArrowRight" || e.key === "ArrowUp" ? 1 : -1)),
            );
    handleBrightness(next, false);
  };

  const handleBrightnessKeyUp = (e: KeyboardEvent) => {
    if (BRIGHTNESS_KEYS.has(e.key)) {
      handleBrightness(getBrightness());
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

  const nearestLevel = (duty: number): number => {
    let bestIndex = 0;
    let bestDistance = Math.abs(duty - BRIGHTNESS_DUTIES[0]);
    for (let i = 1; i < BRIGHTNESS_DUTIES.length; ++i) {
      const distance = Math.abs(duty - BRIGHTNESS_DUTIES[i]);
      if (distance < bestDistance) {
        bestDistance = distance;
        bestIndex = i;
      }
    }
    return bestIndex + 1;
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
          <Tooltip text={`Brightness ${brightnessPercent()} %`}>
            <input
              aria-valuetext={`${brightnessPercent()} %`}
              class="w-full"
              max={BRIGHTNESS_DUTIES[BRIGHTNESS_DUTIES.length - 1]}
              min="0"
              onInput={handleBrightnessInput}
              onKeyDown={handleBrightnessKeyDown}
              onKeyUp={handleBrightnessKeyUp}
              onPointerUp={() => handleBrightness(getBrightness())}
              type="range"
              value={brightnessDuty()}
            />
          </Tooltip>
        </div>
      </div>
    </SidebarSection>
  );
};
