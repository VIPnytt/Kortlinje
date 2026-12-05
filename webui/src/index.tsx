import { render } from "@solidjs/web";
import { WebServer } from "./services/WebServer";
import "./style.css";

render(() => <WebServer />, document.getElementById("webserver") as HTMLElement);
