import {
  mdiContentSave,
  mdiLockOutline,
  mdiWifi,
  mdiWifiRefresh,
  mdiWifiStrength1,
  mdiWifiStrength2,
  mdiWifiStrength3,
  mdiWifiStrength4,
  mdiWifiStrengthOutline,
} from "@mdi/js";
import { type Component, createSignal, For } from "solid-js";
import { Icon } from "../components/Icon";
import { Toast } from "../components/Toast";
import { Tooltip } from "../components/Tooltip";
import { WebSocketWS } from "../extensions/WebSocket";
import { SidebarSectionSecondary, WebUiSidebarSet } from "../extensions/WebUi";

export const name = "Connectivity";

interface WiFi {
  rssi: number;
  ssid: string;
}

const [getCredentialPsk, setCredentialPsk] = createSignal<string>("");
const [getCredentialSsid, setCredentialSsid] = createSignal<string>("");
const [getScan, setScan] = createSignal<WiFi[]>([]);
const [getSaved, setSaved] = createSignal<string[]>([]);
const [getSsid, setSsid] = createSignal<string | undefined>(undefined);

/**
 * Updates saved network names, scan results, and the current SSID from a connectivity payload.
 * Omitted or undefined fields leave the corresponding state unchanged.
 */
export const receiver = (json: { saved?: string[]; scan?: WiFi[]; ssid?: string | undefined }) => {
  json?.saved !== undefined && setSaved(json.saved);
  json?.scan !== undefined && setScan(json.scan);
  json?.ssid !== undefined && setSsid(json.ssid);
};

const { toast } = Toast();

/**
 * Renders the Wi-Fi connection form with scanned network suggestions.
 * Enables submission for a nonempty SSID and a password that is empty or at least eight characters long.
 */
export const MainThird: Component = () => {
  /**
   * Requests a Wi-Fi connection with the entered SSID, omitting an empty password.
   * Queues the request if the WebSocket is not open and shows a notice for up to 60 seconds.
   */
  const handleConnect = () => {
    WebSocketWS.send(
      JSON.stringify({
        [name]: getCredentialPsk().length
          ? {
              key: getCredentialPsk(),
              ssid: getCredentialSsid(),
            }
          : {
              ssid: getCredentialSsid(),
            },
      }),
    );
    toast("Connecting to Wi-Fi...", 60e3);
  };

  return (
    <div class="main">
      <div class="space-y-3 p-5">
        <h2>Wi-Fi</h2>
        <div class="box">
          <div class="space-y-2">
            <div class="grid gap-3">
              <h3>SSID</h3>
              <input
                class="w-full"
                autofocus
                autocomplete="username"
                id="ssid"
                list="scan"
                onInput={(e) => setCredentialSsid(e.currentTarget.value)}
                placeholder={getSsid() ?? "Name"}
                type="text"
                value={getCredentialSsid()}
              />
              <datalist id="scan">
                <For
                  each={getScan()
                    .filter((item) => item.ssid?.length)
                    .toSorted((a, b) => b.rssi - a.rssi)}
                >
                  {(item) => <option value={item.ssid}></option>}
                </For>
              </datalist>
              <h3>Encryption key</h3>
              <input
                class="w-full"
                autocomplete="current-password"
                id="key"
                onInput={(e) => setCredentialPsk(e.currentTarget.value)}
                placeholder={!getCredentialSsid() && getSsid() ? "********" : "Password"}
                type="password"
              />
            </div>
            <button
              class={`action-deactivated mt-3 w-full ${getCredentialPsk().length >= 8 ? "action-positive" : ""}`}
              disabled={
                !getCredentialSsid().length ||
                (getCredentialPsk().length > 0 && getCredentialPsk().length < 8)
              }
              id="connect"
              onClick={handleConnect}
              type="button"
            >
              <Icon class="mr-2" path={mdiContentSave} />
              Connect
            </button>
          </div>
        </div>
      </div>
    </div>
  );
};

export const SidebarThird: Component = () => {
  const handleSelect = (ssid: string) => {
    if (innerWidth < 800) {
      WebUiSidebarSet(false);
    }
    setCredentialSsid(ssid);
    (document.getElementById("key") as HTMLInputElement).focus();
  };

  if (!getScan().length) {
    WebSocketWS.send(
      JSON.stringify({
        [name]: {
          action: "scan",
        },
      }),
    );
  }

  return (
    <SidebarSectionSecondary title="Networks">
      {getScan().length === 0 ? (
        <div class="link">
          <Icon class="mr-2" path={mdiWifiRefresh} />
          Scanning...
        </div>
      ) : (
        <For
          each={getScan()
            .filter((item) => item.rssi >= -80 && item.ssid.length)
            .toSorted((a, b) => b.rssi - a.rssi)}
          keyed={false}
        >
          {(item) => (
            <div class="link">
              <div class="flex-1">
                <Icon
                  class="mr-2"
                  path={
                    item().rssi >= -60
                      ? mdiWifiStrength4
                      : item().rssi >= -65
                        ? mdiWifiStrength3
                        : item().rssi >= -70
                          ? mdiWifiStrength2
                          : item().rssi >= -75
                            ? mdiWifiStrength1
                            : mdiWifiStrengthOutline
                  }
                />
                {item().ssid}
              </div>
              <div class="flex-none">
                <Tooltip
                  text={`${getSaved().includes(item().ssid) ? "Modify" : "Unlock"} ${item().ssid}`}
                >
                  <button
                    class="action-neutral w-full"
                    disabled={getSsid() === item().ssid}
                    onClick={() => handleSelect(item().ssid)}
                    type="button"
                  >
                    <Icon path={getSaved().includes(item().ssid) ? mdiWifi : mdiLockOutline} />
                  </button>
                </Tooltip>
              </div>
            </div>
          )}
        </For>
      )}
    </SidebarSectionSecondary>
  );
};

export const SidebarSecondaryComponent: Component = () => (
  <a class="link" href={`#/${name.toLowerCase()}`}>
    <Icon class="mr-2" path={mdiWifi} />
    {getSsid() ?? "Wi-Fi"}
  </a>
);
