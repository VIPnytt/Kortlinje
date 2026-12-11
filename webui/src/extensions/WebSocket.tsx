import { createReconnectingWS, createWSState } from "@solid-primitives/websocket";
import { createEffect, onCleanup, type ParentComponent } from "solid-js";
import { DEVICE_HOSTNAME } from "../constants/secrets";
import { name as ModeAnimationName, receiver as ModeAnimationReceiver } from "../modes/Animation";
import { name as ModeCountdownName, receiver as ModeCountdownReceiver } from "../modes/Countdown";
import { name as ModeDrawName, receiver as ModeDrawReceiver } from "../modes/Draw";
import { name as ModeTickerName, receiver as ModeTickerReceiver } from "../modes/Ticker";
import { name as ModeWeatherName, receiver as ModeWeatherReceiver } from "../modes/Weather";
import {
  name as ConnectivityName,
  receiver as ConnectivityReceiver,
} from "../services/Connectivity";
import {
  name as DisplayName,
  receiver as DisplayReceiver,
  receiverBinary as DisplayReceiverBinary,
} from "../services/Display";
import { name as FontsName, receiver as FontsReceiver } from "../services/Fonts";
import { name as ModesName, receiver as ModesReceiver } from "../services/Modes";
import { Canonical as WebServerCanonical } from "../services/WebServer";
import { name as ExtensionAlarmName, receiver as ExtensionAlarmReceiver } from "./Alarm";
import { name as ExtensionBatteryName, receiver as ExtensionBatteryReceiver } from "./Battery";
import { name as ExtensionClimateName, receiver as ExtensionClimateReceiver } from "./Climate";
import { name as ExtensionDaylightName, receiver as ExtensionDaylightReceiver } from "./Daylight";
import { name as ExtensionMessageName, receiver as ExtensionMessageReceiver } from "./Message";
import { name as ExtensionMirrorName, receiver as ExtensionMirrorReceiver } from "./Mirror";
import {
  name as ExtensionPhotocellName,
  receiver as ExtensionPhotocellReceiver,
} from "./Photocell";
import { name as ExtensionPlaylistName, receiver as ExtensionPlaylistReceiver } from "./Playlist";

export const name = "WebSocket";
export const WebSocketUrl = `ws://${DEVICE_HOSTNAME}.local/ws`;

export const WebSocketWS = createReconnectingWS(
  `ws://${import.meta.env.PROD ? location.hostname : `${DEVICE_HOSTNAME}.local`}/ws`,
);
WebSocketWS.addEventListener("open", (ev) => {
  if (ev.target instanceof WebSocket) {
    ev.target.binaryType = "arraybuffer";
    const view = new DataView(new ArrayBuffer(8));
    view.setBigInt64(0, BigInt(Math.round(Date.now() / 1e3)), true);
    ev.target.send(view);
  }
});

export const WebSocketState = createWSState(WebSocketWS);

export const WebSocketmessages: ParentComponent = (props) => {
  createEffect(
    () => WebSocketState() === WebSocketWS.OPEN,
    (isOpen) => {
      if (isOpen) {
        WebServerCanonical();
      }
    },
  );
  const onMessage = (ev: MessageEvent) => {
    if (ev.data instanceof ArrayBuffer) {
      DisplayReceiverBinary(ev.data);
    } else {
      try {
        const json = JSON.parse(ev.data);
        json[ConnectivityName] && ConnectivityReceiver(json[ConnectivityName]);
        json[DisplayName] && DisplayReceiver(json[DisplayName]);
        json[FontsName] && FontsReceiver(json[FontsName]);
        json[ModesName] && ModesReceiver(json[ModesName]);
        json[ExtensionAlarmName] && ExtensionAlarmReceiver(json[ExtensionAlarmName]);
        json[ExtensionBatteryName] && ExtensionBatteryReceiver(json[ExtensionBatteryName]);
        json[ExtensionClimateName] && ExtensionClimateReceiver(json[ExtensionClimateName]);
        json[ExtensionDaylightName] && ExtensionDaylightReceiver(json[ExtensionDaylightName]);
        json[ExtensionMessageName] && ExtensionMessageReceiver(json[ExtensionMessageName]);
        json[ExtensionMirrorName] && ExtensionMirrorReceiver(json[ExtensionMirrorName]);
        json[ExtensionPhotocellName] && ExtensionPhotocellReceiver(json[ExtensionPhotocellName]);
        json[ExtensionPlaylistName] && ExtensionPlaylistReceiver(json[ExtensionPlaylistName]);
        json[ModeAnimationName] && ModeAnimationReceiver(json[ModeAnimationName]);
        json[ModeCountdownName] && ModeCountdownReceiver(json[ModeCountdownName]);
        json[ModeDrawName] && ModeDrawReceiver(json[ModeDrawName]);
        json[ModeTickerName] && ModeTickerReceiver(json[ModeTickerName]);
        json[ModeWeatherName] && ModeWeatherReceiver(json[ModeWeatherName]);
      } catch (err) {
        console.error("Malformed WebSocket JSON:", err, ev.data);
      }
    }
  };
  WebSocketWS.addEventListener("message", onMessage);
  onCleanup(() => WebSocketWS.removeEventListener("message", onMessage));
  return props.children;
};
