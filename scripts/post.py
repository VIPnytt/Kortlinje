import typing

from src.components.board import Board
from src.components.libpico import LibPico
from src.extensions.ota import Ota

if typing.TYPE_CHECKING:
    from .src.components.types import Environment


def main() -> None:
    globals()["Import"]("env")
    env = typing.cast("Environment", globals()["env"])
    targets = typing.cast("list[str]", globals()["COMMAND_LINE_TARGETS"])
    LibPico(env).post()
    Board(env).post()
    Ota.post(env, targets)


if __name__ == "SCons.Script":
    main()
