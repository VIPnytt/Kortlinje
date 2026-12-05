import { mdiBriefcaseVariantOutline } from "@mdi/js";
import { type Component, Match, Switch } from "solid-js";
import { Icon } from "../components/Icon";
import {
  Actions as ExtensionAlarmActions,
  Link as ExtensionAlarmLink,
  name as ExtensionAlarmName,
  MainThird as ExtensionAlarmThird,
} from "../extensions/Alarm";
import { Actions as ExtensionClimateActions } from "../extensions/Climate";
import {
  Actions as ExtensionDaylightActions,
  Link as ExtensionDaylightLink,
  name as ExtensionDaylightName,
  MainThird as ExtensionDaylightThird,
} from "../extensions/Daylight";
import {
  Actions as ExtensionMessageActions,
  Link as ExtensionMessageLink,
  name as ExtensionMessageName,
  MainThird as ExtensionMessageThird,
} from "../extensions/Message";
import {
  Actions as ExtensionMirrorActions,
  Link as ExtensionMirrorLink,
  name as ExtensionMirrorName,
  MainThird as ExtensionMirrorThird,
} from "../extensions/Mirror";
import {
  Link as ExtensionOtaLink,
  name as ExtensionOtaName,
  MainThird as ExtensionOtaThird,
} from "../extensions/Ota";
import {
  Actions as ExtensionPhotocellActions,
  Link as ExtensionPhotocellLink,
  name as ExtensionPhotocellName,
  MainThird as ExtensionPhotocellThird,
} from "../extensions/Photocell";
import {
  Actions as ExtensionPlaylistActions,
  Link as ExtensionPlaylistLink,
  name as ExtensionPlaylistName,
  MainThird as ExtensionPlaylistThird,
} from "../extensions/Playlist";
import { MainSecondary as DeviceMainSecondary } from "./Device";
import { name as ExtensionsName } from "./Extensions";
import { SidebarSectionSecondary, WebServerPath } from "./WebServer";

export const name = "Extensions";

export const Footer: Component = () => (
  <>
    <div class="hr mt-auto mb-3" />
    <div class="space-y-3">
      <ExtensionClimateActions />
    </div>
  </>
);

export const SidebarSecondary: Component = () => (
  <SidebarSectionSecondary title={name}>
    <div class="space-y-3">
      <ExtensionAlarmActions />
      <ExtensionDaylightActions />
      <ExtensionMessageActions />
      <ExtensionMirrorActions />
      <ExtensionPhotocellActions />
      <ExtensionPlaylistActions />
      <a class="link" href={`#/${name.toLowerCase()}`}>
        <Icon class="mr-2" path={mdiBriefcaseVariantOutline} />
        More {name.toLowerCase()}...
      </a>
    </div>
  </SidebarSectionSecondary>
);

export const MainThird: Component = () => (
  <Switch fallback={<DeviceMainSecondary />}>
    <Match
      when={
        WebServerPath() === `/${ExtensionsName.toLowerCase()}/${ExtensionAlarmName.toLowerCase()}`
      }
    >
      <ExtensionAlarmThird />
    </Match>
    <Match
      when={
        WebServerPath() ===
        `/${ExtensionsName.toLowerCase()}/${ExtensionDaylightName.toLowerCase()}`
      }
    >
      <ExtensionDaylightThird />
    </Match>
    <Match
      when={
        WebServerPath() === `/${ExtensionsName.toLowerCase()}/${ExtensionMessageName.toLowerCase()}`
      }
    >
      <ExtensionMessageThird />
    </Match>
    <Match
      when={
        WebServerPath() === `/${ExtensionsName.toLowerCase()}/${ExtensionMirrorName.toLowerCase()}`
      }
    >
      <ExtensionMirrorThird />
    </Match>
    <Match
      when={
        WebServerPath() === `/${ExtensionsName.toLowerCase()}/${ExtensionOtaName.toLowerCase()}`
      }
    >
      <ExtensionOtaThird />
    </Match>
    <Match
      when={
        WebServerPath() ===
        `/${ExtensionsName.toLowerCase()}/${ExtensionPhotocellName.toLowerCase()}`
      }
    >
      <ExtensionPhotocellThird />
    </Match>
    <Match
      when={
        WebServerPath() ===
        `/${ExtensionsName.toLowerCase()}/${ExtensionPlaylistName.toLowerCase()}`
      }
    >
      <ExtensionPlaylistThird />
    </Match>
  </Switch>
);

export const SidebarThird: Component = () => (
  <SidebarSectionSecondary title={name}>
    <ExtensionAlarmLink />
    <ExtensionDaylightLink />
    <ExtensionMessageLink />
    <ExtensionMirrorLink />
    <ExtensionOtaLink />
    <ExtensionPhotocellLink />
    <ExtensionPlaylistLink />
  </SidebarSectionSecondary>
);
