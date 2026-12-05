import { mdiTarget, mdiTimerSand, mdiTimerSandComplete } from "@mdi/js";
import Cookies from "js-cookie";
import { type Component, createSignal } from "solid-js";
import { Temporal } from "temporal-polyfill-lite";
import { Icon } from "../components/Icon";
import { Toast } from "../components/Toast";
import { Tooltip } from "../components/Tooltip";
import { WebSocketWS } from "../extensions/WebSocket";
import { name as DisplayName, DisplayPower } from "../services/Display";
import { ModesMode, name as ModesName } from "../services/Modes";
import { SidebarSection } from "../services/WebServer";

export const name = "Countdown";

const [getActive, setActive] = createSignal<boolean>(false);
const [getMinutes, setMinutes] = createSignal<number>(
  parseInt(Cookies.get(`${name}.minutes`) ?? "10", 10),
);
const [getSeconds, setSeconds] = createSignal<number>(
  parseInt(Cookies.get(`${name}.seconds`) ?? "0", 10),
);
const [getTimestamp, setTimestamp] = createSignal<string>(
  Temporal.Now.plainTimeISO()
    .add({
      minutes: getMinutes(),
      seconds: getSeconds(),
    })
    .toString({
      smallestUnit: "minute",
    }),
);

export const receiver = (json: { event?: string; timestamp?: string }) => {
  json?.event !== undefined && event(json.event);
  json?.timestamp !== undefined && setTimestamp(json.timestamp);
};

let timer: ReturnType<typeof setTimeout> | undefined;

const { toast } = Toast();

const clearCountdown = () => {
  if (timer !== undefined) {
    clearTimeout(timer);
    timer = undefined;
  }
  setActive(false);
};

const event = (action: string) => {
  switch (action) {
    case "done":
      clearCountdown();
      toast(`${name} ended`, 60e3);
      break;
  }
};

const formatDuration = (minutes = getMinutes(), seconds = getSeconds()) =>
  `${minutes}:${seconds.toString().padStart(2, "0")}`;

const handleRelative = (minutes = getMinutes(), seconds = getSeconds()) => {
  const duration = minutes * 60 + seconds;
  WebSocketWS.send(
    JSON.stringify({
      [name]: {
        time: duration,
      },
      ...(!DisplayPower() && {
        [DisplayName]: {
          power: true,
        },
      }),
      ...(ModesMode() !== name && {
        [ModesName]: {
          mode: name,
        },
      }),
    }),
  );
  startCountdown(duration * 1_000);
  toast(`${formatDuration(minutes, seconds)} ${name.toLowerCase()} started`);
  Cookies.set(`${name}.minutes`, minutes.toString(), {
    expires: 365,
  });
  Cookies.set(`${name}.seconds`, seconds.toString(), {
    expires: 365,
  });
};

const handleRelativeInput = (minutes: number, seconds: number, send = false) => {
  const m = Number.isNaN(minutes) ? 0 : Math.min(99, Math.max(0, minutes));
  const s = Number.isNaN(seconds) ? 0 : Math.min(59, Math.max(0, seconds));
  setMinutes(m);
  setSeconds(s);
  setTimestamp(
    Temporal.Now.plainTimeISO()
      .add({
        minutes: m,
        seconds: s,
      })
      .toString({
        smallestUnit: "second",
      }),
  );
  if (send) {
    handleRelative(m, s);
  }
};

const handleAbsoluteInput = (timestamp: string, send = false) => {
  if (!timestamp) {
    return;
  }
  const target = Temporal.PlainTime.from(timestamp);
  const now = Temporal.Now.plainTimeISO().round({
    roundingMode: "trunc",
    smallestUnit: "minute",
  });
  let totalMinutes = now.until(target, {
    largestUnit: "minutes",
  }).minutes;
  if (totalMinutes < 0) {
    totalMinutes += 1440;
  }
  setMinutes(Math.min(99, totalMinutes));
  setSeconds(totalMinutes > 99 ? 59 : 0);
  setTimestamp(target.toString());
  if (send) {
    let remainingSeconds = Temporal.Now.plainTimeISO().until(target, {
      largestUnit: "seconds",
    }).seconds;
    if (remainingSeconds <= 0) {
      remainingSeconds += 86_400;
    }
    startCountdown(remainingSeconds * 1_000);
    WebSocketWS.send(
      JSON.stringify({
        [name]: {
          timestamp: target.toString(),
        },
      }),
    );
  }
};

const startCountdown = (durationMs: number) => {
  clearCountdown();
  if (durationMs > 0) {
    setActive(true);
    timer = setTimeout(() => {
      timer = undefined;
      setActive(false);
    }, durationMs);
  }
};

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ModesName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiTimerSand} />
      {name}
    </a>
    <Tooltip text={`Start ${formatDuration()} ${name.toLowerCase()}`}>
      <button
        class={`w-full ${getActive() ? "action-activated" : "canvas-action-neutral"}`}
        disabled={getActive() || (!getMinutes() && !getSeconds())}
        onClick={() => handleRelative()}
        type="button"
      >
        <Icon path={getActive() ? mdiTimerSandComplete : mdiTimerSand} />
      </button>
    </Tooltip>
  </div>
);

export const Link: Component = () => (
  <Tooltip text={`${name} timer`}>
    <a class="link" href={`#/${ModesName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiTimerSand} />
      {name}
    </a>
  </Tooltip>
);

export const Sidebar: Component = () => (
  <SidebarSection>
    <div class="space-y-3">
      <div class="action grid-cols-[--spacing(4)_1fr_1fr]">
        <Icon path={mdiTimerSand} />
        <div class="relative">
          <input
            class="pr-6 text-right w-full"
            max="99"
            min="0"
            name="minutes"
            onChange={(e) => handleRelativeInput(e.currentTarget.valueAsNumber, getSeconds(), true)}
            type="number"
            value={getMinutes()}
          />
          <span class="absolute text-content-alt-light dark:text-content-alt-dark right-3 top-1/2 -translate-y-1/2 text-sm">
            m
          </span>
        </div>
        <div class="relative">
          <input
            class="pr-6 text-right w-full"
            max="59"
            min="0"
            name="seconds"
            onChange={(e) => handleRelativeInput(getMinutes(), e.currentTarget.valueAsNumber, true)}
            type="number"
            value={getSeconds()}
          />
          <span class="absolute text-content-alt-light dark:text-content-alt-dark right-3 top-1/2 -translate-y-1/2 text-sm">
            s
          </span>
        </div>
      </div>
      <div class="action grid-cols-[--spacing(4)_1fr]">
        <Icon path={mdiTarget} />
        <input
          class="w-full"
          min={Temporal.Now.plainTimeISO().toString({
            smallestUnit: "minute",
          })}
          onChange={(e) => handleAbsoluteInput(e.currentTarget.value, true)}
          type="time"
          value={getTimestamp().slice(0, 5)}
        />
      </div>
    </div>
  </SidebarSection>
);

export const Main: Component = () => (
  <div class="main">
    <div class="space-y-3 p-5">
      <h2>{name}</h2>
      <div class="box">
        <div class="space-y-3">
          <div class="action grid-cols-[--spacing(4)_1fr_1fr]">
            <Icon path={mdiTimerSand} />
            <div class="relative">
              <input
                class="pr-6 text-right w-full"
                max="99"
                min="0"
                name="minutes"
                onInput={(e) => handleRelativeInput(e.currentTarget.valueAsNumber, getSeconds())}
                type="number"
                value={getMinutes()}
              />
              <span class="absolute text-content-alt-light dark:text-content-alt-dark right-3 top-1/2 -translate-y-1/2 text-sm">
                m
              </span>
            </div>
            <div class="relative">
              <input
                class="pr-6 text-right w-full"
                max="59"
                min="0"
                name="seconds"
                onInput={(e) => handleRelativeInput(getMinutes(), e.currentTarget.valueAsNumber)}
                type="number"
                value={getSeconds()}
              />
              <span class="absolute text-content-alt-light dark:text-content-alt-dark right-3 top-1/2 -translate-y-1/2 text-sm">
                s
              </span>
            </div>
          </div>
          <div class="action grid-cols-[--spacing(4)_1fr]">
            <Icon path={mdiTarget} />
            <input
              class="w-full"
              min={Temporal.Now.plainTimeISO().toString({
                smallestUnit: "minute",
              })}
              onInput={(e) => handleAbsoluteInput(e.currentTarget.value)}
              type="time"
              value={getTimestamp().slice(0, 5)}
            />
          </div>
          <button
            class="action-positive mt-3 w-full"
            disabled={!getMinutes() && !getSeconds()}
            onClick={() => handleRelative()}
            type="button"
          >
            <Icon class="mr-2" path={mdiTimerSand} />
            Start
          </button>
        </div>
      </div>
    </div>
  </div>
);
