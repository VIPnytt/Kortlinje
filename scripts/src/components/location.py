import typing

if typing.TYPE_CHECKING:
    from ..kortlinje import Kortlinje


class Location:
    def __init__(self, project: "Kortlinje") -> None:
        self.project = project

    def configure(self) -> None:
        location = self.project.toml.setdefault("location", {})
        for option in (
            "latitude",
            "longitude",
        ):
            if option not in location:
                location[option] = 0.0
