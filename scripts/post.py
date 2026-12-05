import typing

from src.components.board import Board
from src.components.libpico import LibPico

if typing.TYPE_CHECKING:
    from .src.components.types import Environment


def main() -> None:
    globals()["Import"]("env")
    env = typing.cast("Environment", globals()["env"])
    LibPico(env).post()
    Board(env).post()


if __name__ == "SCons.Script":
    main()
