import { mdiClockDigital } from "@mdi/js";
import { type Component, createSignal } from "solid-js";
import { Icon } from "../components/Icon";
import { Tooltip } from "../components/Tooltip";
import { DEVICE_NAME } from "../constants/secrets";
import { VERSION } from "../constants/version";
import { MainComponent as WebServerMainComponent } from "./WebServer";

export const name = "Device";

const [getLatest, setLatest] = createSignal<string>(VERSION);

export const receiver = (json: { latest?: string }) => {
  json?.latest !== undefined && setLatest(json.latest);
};

export const Link: Component = () => (
  <div class="link">
    <a class="flex-1" href="https://github.com/VIPnytt/Kortlinje" rel="noopener" target="_blank">
      <Icon class="mr-2" path={mdiClockDigital} />
      Kortlinje
    </a>
    <a
      class="text-content-alt-light dark:text-content-alt-dark flex-none"
      href="https://github.com/VIPnytt/Kortlinje/releases/latest"
      rel="noopener"
      target="_blank"
    >
      <Tooltip
        text={getLatest() === VERSION ? "Release notes" : `Update available: ${getLatest()}`}
      >
        {VERSION}
      </Tooltip>
    </a>
  </div>
);

export const MainSecondary: Component = () => (
  <WebServerMainComponent icon={mdiClockDigital} title={DEVICE_NAME} />
);
