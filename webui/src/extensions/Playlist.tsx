import { mdiDelete, mdiPlay, mdiPlaylistPlay, mdiPlus, mdiStop } from "@mdi/js";
import Cookies from "js-cookie";
import { type Component, createSignal, For } from "solid-js";

import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { name as ExtensionsName } from "../services/Extensions";
import { ModesCollection, name as ModesName } from "../services/Modes";
import { WebSocketWS } from "./WebSocket";

export const name = "Playlist";

interface Item {
  duration: number;
  mode: string;
}

const [getDuration, setDuration] = createSignal<number>(
  parseInt(Cookies.get(`${name}.duration`) || "60", 10),
);
const [getSchedule, setSchedule] = createSignal<Item[]>([]);
const [isPlaying, setPlay] = createSignal<boolean>(false);

export const receiver = (json: { play?: boolean; schedule?: Item[] }) => {
  json?.play !== undefined && setPlay(json.play);
  json?.schedule !== undefined && setSchedule(json.schedule);
};

const handlePlay = () => {
  const playing = !isPlaying();
  setPlay(playing);
  WebSocketWS.send(
    JSON.stringify({
      [name]: {
        play: playing,
        schedule: getSchedule(),
      },
    }),
  );
};

export const Actions: Component = () => (
  <div class="action">
    <a href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiPlaylistPlay} />
      {name}
    </a>
    <Tooltip
      text={`${isPlaying() ? "Stop" : "Play"} ${name.toLowerCase()} of ${getSchedule().length} ${ModesName.toLowerCase()}`}
    >
      <button
        class={`w-full ${isPlaying() ? "action-activated" : "action-deactivated"}`}
        disabled={!getSchedule().length}
        onClick={handlePlay}
        type="button"
      >
        <Icon path={isPlaying() ? mdiStop : mdiPlay} />
      </button>
    </Tooltip>
  </div>
);

export const Link: Component = () => (
  <Tooltip text={`Schedule ${ModesName.toLowerCase()}`}>
    <a class="link" href={`#/${ExtensionsName.toLowerCase()}/${name.toLowerCase()}`}>
      <Icon class="mr-2" path={mdiPlaylistPlay} />
      {name}
    </a>
  </Tooltip>
);

export const MainThird: Component = () => {
  const handleAdd = () => {
    setSchedule([
      ...getSchedule(),
      {
        duration: getDuration(),
        mode: ModesCollection()[Math.round(Math.random() * (ModesCollection().length - 1))],
      },
    ]);
  };

  const handleDuration = (index: number, duration: number) => {
    setDuration(duration);
    setSchedule(
      getSchedule().map((item, i) =>
        i === index
          ? {
              ...item,
              duration,
            }
          : item,
      ),
    );
    Cookies.set(`${name}.duration`, duration.toString(), {
      expires: 365,
    });
  };

  const handleMode = (index: number, name: string) => {
    setSchedule(
      getSchedule().map((item, i) =>
        i === index
          ? {
              ...item,
              mode: name,
            }
          : item,
      ),
    );
  };

  const handleRemove = (index: number) => {
    setSchedule(getSchedule().filter((_, idx) => idx !== index));
  };

  return (
    <div class="main">
      <div class="space-y-3 p-5">
        <h2>{name}</h2>
        <div class="box">
          <div class="space-y-3">
            {getSchedule().length && (
              <>
                <h3>{ModesName}</h3>
                <For each={getSchedule()} keyed={false}>
                  {(item, index) => (
                    <div class="flex items-center gap-3">
                      <select
                        class="w-full"
                        disabled={isPlaying()}
                        onChange={(e) => handleMode(index, e.currentTarget.value)}
                        value={item().mode}
                      >
                        <For each={ModesCollection()}>{(mode) => <option>{mode}</option>}</For>
                      </select>
                      <div class="relative">
                        <input
                          class="text-right pr-6 w-24"
                          disabled={isPlaying()}
                          max={2 ** 16 - 1}
                          min="5"
                          onInput={(e) => handleDuration(index, e.currentTarget.valueAsNumber)}
                          step="5"
                          type="number"
                          value={item().duration}
                        />
                        <span class="absolute text-content-alt-light dark:text-content-alt-dark right-3 top-1/2 -translate-y-1/2 text-sm">
                          s
                        </span>
                      </div>
                      <div class="flex-none">
                        <button
                          class="action-negative"
                          disabled={isPlaying() || getSchedule().length <= 2}
                          onClick={() => handleRemove(index)}
                          type="button"
                        >
                          <Icon path={mdiDelete} />
                        </button>
                      </div>
                    </div>
                  )}
                </For>
              </>
            )}
            <div class="grid grid-cols-2 gap-3 mt-3">
              <Tooltip text="Add mode">
                <button
                  class={`action-neutral w-full ${getSchedule().length < 2 ? `bg-neutral-light dark:enabled:bg-neutral-dark text-interactive-light dark:text-content-dark` : ""}`}
                  disabled={isPlaying()}
                  onClick={handleAdd}
                  type="button"
                >
                  <Icon path={mdiPlus} />
                </button>
              </Tooltip>
              <Tooltip text={`${isPlaying() ? "Stop" : "Play"} ${name.toLowerCase()}`}>
                <button
                  class={`w-full ${isPlaying() ? "action-activated" : "action-positive"}`}
                  disabled={getSchedule().length < 2}
                  onClick={handlePlay}
                  type="button"
                >
                  <Icon path={isPlaying() ? mdiStop : mdiPlay} />
                </button>
              </Tooltip>
            </div>
          </div>
        </div>
      </div>
    </div>
  );
};
