import typing

if typing.TYPE_CHECKING:
    from ..kortlinje import Kortlinje


class Weather:
    HOSTS: typing.Final[tuple[str, ...]] = (
        "api.met.no",
        "api.open-meteo.com",
        "wttr.in",
    )
    NAME: typing.Final[str] = "Weather"

    def __init__(self, project: "Kortlinje") -> None:
        """Initialize the weather mode with a project reference."""
        self.project = project

    def configure(self) -> None:
        if self.project.certificate:
            for hostname in self.HOSTS:
                self.project.certificate.add_host(hostname)
