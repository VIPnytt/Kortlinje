import { mdiThermometer, mdiWaterPercent } from "@mdi/js";
import { type Component, createSignal } from "solid-js";
import { Icon } from "../components/Icon";
import { DEVICE_TEMPERATURE_UNIT } from "../constants/secrets";

export const name = "Climate";

const [getHumidity, setHumidity] = createSignal<number | undefined>(undefined);
const [getTemperature, setTemperature] = createSignal<number | undefined>(undefined);

export const receiver = (json: { humidity?: number; temperature?: number }) => {
  json?.humidity !== undefined && setHumidity(json.humidity);
  json?.temperature !== undefined && setTemperature(json.temperature);
};

export const Actions: Component = () => (
  <>
    <div class="link">
      <div class="flex-1">
        <Icon class="mr-2" path={mdiThermometer} />
        Temperature
      </div>
      <div class="text-content-alt-light dark:text-content-alt-dark flex-none">
        {getTemperature()?.toFixed(1)} {DEVICE_TEMPERATURE_UNIT}
      </div>
    </div>
    <div class="link">
      <div class="flex-1">
        <Icon class="mr-2" path={mdiWaterPercent} />
        Humidity
      </div>
      <div class="text-content-alt-light dark:text-content-alt-dark flex-none">
        {getHumidity()} %
      </div>
    </div>
  </>
);
