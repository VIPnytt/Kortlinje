import pathlib
import typing

if typing.TYPE_CHECKING:
    from ..components.types import Node
    from ..kortlinje import Kortlinje


class Mqtt:
    NAME: typing.Literal["MQTT"] = "MQTT"
    project: "Kortlinje"
    auth: str | None

    def __init__(self, project: "Kortlinje") -> None:
        self.auth = None
        self.project = project

    def configure(self) -> None:
        mqtt = self.project.toml.setdefault("mqtt", {})
        for key in ("host", "username", "password"):
            mqtt.setdefault(key, "")

    def finalize(self) -> None:
        self.project.env.AddBuildMiddleware(self._callback, "*")

    @staticmethod
    def _callback(node: "Node") -> "Node | None":
        path = pathlib.Path(node.srcnode().get_path())
        if (
            "libdeps" in path.parts
            and "LWMQTT" in path.parts
            and path.name not in {"client.c", "helpers.c", "packet.c", "string.c"}
        ):
            return None
        return node
