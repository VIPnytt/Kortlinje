import {
  mdiBatteryHigh,
  mdiBatteryLow,
  mdiBatteryMedium,
  mdiBatteryOutline,
  mdiBatteryRemoveOutline,
} from "@mdi/js";
import { type Component, createSignal } from "solid-js";
import { Icon } from "../components/Icon";

export const name = "Battery";

const [getVoltage, setVoltage] = createSignal<number | undefined>(undefined);

export const receiver = (json: { voltage?: number }) => {
  json?.voltage !== undefined && setVoltage(json.voltage);
};

const icon = () => {
  const voltage = getVoltage() || 0;
  if (voltage > 2.5) return mdiBatteryHigh;
  if (voltage > 2.3) return mdiBatteryMedium;
  if (voltage > 2.1) return mdiBatteryLow;
  if (voltage > 1.8) return mdiBatteryOutline;
  return mdiBatteryRemoveOutline;
};

export const Link: Component = () => (
  <div class="link">
    <div class="flex-1">
      <Icon class="mr-2" path={icon()} />
      Battery
    </div>
    <div class="text-content-alt-light dark:text-content-alt-dark flex-none">
      {getVoltage() === undefined ? "Unknown" : `${getVoltage()?.toFixed(1)} V`}
    </div>
  </div>
);
