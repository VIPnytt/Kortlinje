import { render } from "@solidjs/web";

import { WebUi } from "./extensions/WebUi";

import "./style.css";

render(() => <WebUi />, document.getElementById("webui") as HTMLElement);
