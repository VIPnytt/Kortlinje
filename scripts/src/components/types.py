import collections.abc
import pathlib
import typing


class Action:
    """SCons executable action wrapper."""

    list: list[typing.Any]


type _Action = Action
type _ActionCallback = collections.abc.Callable[[list[typing.Any], list[typing.Any], Environment], int | None]


class Executor:
    """SCons target action executor."""

    action_list: list[Action]


class BoardConfig:
    def get(self, key: str, default: typing.Any = None) -> typing.Any:
        """Declare board configuration lookup; this placeholder raises NotImplementedError."""
        raise NotImplementedError

    def update(self, key: str, value: typing.Any) -> None:
        raise NotImplementedError


class PioPlatform:
    """PlatformIO platform manager interface."""

    packages: dict[str, dict[str, typing.Any]]

    def get_package_dir(self, name: str) -> str | None:
        """Return the filesystem directory path for an installed PlatformIO package.

        Parameters:
            name (str): The package identifier (e.g., 'tool-picotool-rp2040-earlephilhower').

        Returns:
            str | None: The resolved package directory path, or None if unavailable.
        """
        raise NotImplementedError


class ProjectConfig:
    def get(self, section: str, option: str, default: typing.Any = None) -> typing.Any:
        """Declare project option lookup within a section; this placeholder raises NotImplementedError."""
        raise NotImplementedError


class Node:
    """SCons directed acyclic graph (DAG) filesystem node."""

    def exists(self) -> bool:
        """Check whether the node exists on the filesystem."""
        raise NotImplementedError

    def get_abspath(self) -> str:
        """Return the absolute path string representation of the node."""
        raise NotImplementedError

    def get_executor(self) -> Executor:
        """Return the action executor bound to this node."""
        raise NotImplementedError

    def get_path(self) -> str:
        """Return the path string representation of the node."""
        raise NotImplementedError

    def has_builder(self) -> bool:
        """Check whether the node has an associated SCons builder."""
        raise NotImplementedError

    def srcnode(self) -> "Node":
        """Return the original source node corresponding to this variant-dir node."""
        raise NotImplementedError


class Environment:
    def __getitem__(self, key: str) -> str:
        """Retrieve an environment value by key.

        Returns:
            str: The value associated with the key
        """
        raise NotImplementedError

    def __setitem__(self, key: str, value: typing.Any) -> None:
        """Assign an environment construction variable by key.

        Parameters:
            key (str): The construction variable name.
            value (typing.Any): The value to assign.
        """
        raise NotImplementedError

    def Action(
        self,
        action: str | _Action | _ActionCallback,
        cmdstr: str | None = None,
    ) -> _Action:
        """Wrap a command string or Python callable in an SCons Action.

        Parameters:
            action (str | _Action | _ActionCallback): Command or callback receiving ``(target, source, env)``.
            cmdstr (str | None): Optional summary message displayed when the action runs.

        Returns:
            _Action: The wrapped SCons Action object.
        """
        raise NotImplementedError

    def AddBuildMiddleware(
        self,
        callback: (
            collections.abc.Callable[[Node], Node | None] | collections.abc.Callable[["Environment", Node], Node | None]
        ),
        pattern: str | None = None,
    ) -> None:
        """Register a middleware callback to inspect, modify, or exclude build source nodes.

        Parameters:
            callback (collections.abc.Callable): A function accepting ``(node)`` or ``(env, node)`` and returning a ``Node`` or ``None`` to exclude it from the build.
            pattern (str | None): Optional glob pattern restricting which source file paths invoke the middleware.
        """
        raise NotImplementedError

    def AddPostAction(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        action: str | _Action | _ActionCallback,
    ) -> None:
        """Register an action to run after the specified build target completes.

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): The build target associated with the action.
            action (str | _Action | _ActionCallback): A command, SCons Action, or callback receiving the target nodes, source nodes, and environment.
        """
        raise NotImplementedError

    def AddPreAction(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        action: str | _Action | _ActionCallback,
    ) -> None:
        """Register an action to run before the specified build target executes.

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): The build target associated with the action.
            action (str | _Action | _ActionCallback): A command, SCons Action, or callback receiving the target nodes, source nodes, and environment.
        """
        raise NotImplementedError

    def Alias(
        self,
        alias: str,
        source: str | Node | collections.abc.Sequence[str | Node] | None = None,
        action: typing.Any = None,
    ) -> list[Node]:
        """Create or lookup one or more SCons Alias nodes.

        Parameters:
            alias (str): The alias target name (e.g., 'upload').
            source (str | Node | collections.abc.Sequence[str | Node] | None): Optional prerequisite targets.
            action (typing.Any): Optional action(s) attached to the alias.

        Returns:
            list[Node]: The list of Alias nodes matching the identifier.
        """
        raise NotImplementedError

    def Append(self, **kwargs: typing.Any) -> None:
        """Appends values to environment variables.

        Parameters:
            **kwargs (typing.Any): Variable names mapped to values to append.
        """
        raise NotImplementedError

    def BoardConfig(self) -> BoardConfig:
        raise NotImplementedError

    def Clone(self, **kwargs: typing.Any) -> "Environment":
        """Create a shallow copy of the construction environment with optional variable overrides.

        Parameters:
            **kwargs (typing.Any): Construction variables to override in the cloned environment.

        Returns:
            Environment: The cloned construction environment.
        """
        raise NotImplementedError

    def Command(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        source: str | Node | collections.abc.Sequence[str | Node | collections.abc.Sequence[str | Node]],
        action: str | _Action | _ActionCallback,
        **kwargs: typing.Any,
    ) -> list[Node]:
        """Register a custom build step producing target node(s) from source node(s).

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): Output file path(s) or node(s).
            source (str | Node | collections.abc.Sequence): Input file path(s), node(s), or nested builder outputs.
            action (str | _Action | _ActionCallback): Command, Action, or callback that produces ``target``.
            **kwargs (typing.Any): Optional construction variable overrides for this command.

        Returns:
            list[Node]: The created target node(s).
        """
        raise NotImplementedError

    def Depends(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        dependency: str | Node | collections.abc.Sequence[str | Node],
    ) -> list[Node]:
        """Explicitly declare a dependency between build targets and prerequisites.

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): Target node(s) to invalidate when dependencies change.
            dependency (str | Node | collections.abc.Sequence[str | Node]): Prerequisite file node(s).

        Returns:
            list[Node]: The list of target nodes associated with this dependency.
        """
        raise NotImplementedError

    def Dir(self, name: str | pathlib.Path) -> Node:
        """Bind or lookup a Directory node in SCons's filesystem graph.

        Parameters:
            name (str | pathlib.Path): Relative or project-root anchored ('#') directory path.

        Returns:
            Node: The resolved directory node.
        """
        raise NotImplementedError

    def Dump(self, *key: str, format: typing.Literal["pretty", "json"] = "pretty") -> str:
        """Serialize environment construction variables to a formatted string.

        Parameters:
            *key (str): Optional variable name(s) to dump; dumps the entire environment if omitted.
            format (typing.Literal["pretty", "json"]): Output format, either 'pretty' or 'json'.

        Returns:
            str: The formatted string representation of the environment or selected variables.
        """
        raise NotImplementedError

    def ElfToBin(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        source: str | Node | collections.abc.Sequence[str | Node],
        **kwargs: typing.Any,
    ) -> list[Node]:
        """Convert an ELF executable into a raw binary (.bin) file.

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): Output binary path(s) or node(s).
            source (str | Node | collections.abc.Sequence[str | Node]): Input ELF file path(s) or node(s).
            **kwargs (typing.Any): Optional construction variable overrides.

        Returns:
            list[Node]: The generated binary file node(s).
        """
        raise NotImplementedError

    def File(self, name: str | pathlib.Path) -> Node:
        """Bind or lookup a File node in SCons's filesystem graph.

        Parameters:
            name (str | pathlib.Path): Relative or project-root anchored ('#') file path.

        Returns:
            Node: The resolved file node.
        """
        raise NotImplementedError

    def get(self, key: str, default: typing.Any = None) -> typing.Any:
        """Retrieve an environment construction variable, returning a default if absent.

        Parameters:
            key (str): The construction variable name.
            default (typing.Any): Value returned when ``key`` is not defined.

        Returns:
            typing.Any: The variable value or ``default``.
        """
        raise NotImplementedError

    def GetProjectConfig(self) -> ProjectConfig:
        raise NotImplementedError

    def GetProjectOption(self, option: str, default: typing.Any = None) -> typing.Any:
        raise NotImplementedError

    def IsCleanTarget(self) -> bool:
        raise NotImplementedError

    def Object(
        self,
        target: str | Node | collections.abc.Sequence[str | Node],
        source: str | Node | collections.abc.Sequence[str | Node] | None = None,
        **kwargs: typing.Any,
    ) -> list[Node]:
        """Compile source file(s) into object file node(s).

        Parameters:
            target (str | Node | collections.abc.Sequence[str | Node]): Target object path(s) (or source if ``source`` is omitted).
            source (str | Node | collections.abc.Sequence[str | Node] | None): Source file path(s) to compile.
            **kwargs (typing.Any): Optional construction variable overrides.

        Returns:
            list[Node]: The compiled object node(s).
        """
        raise NotImplementedError

    def PioPlatform(self) -> PioPlatform:
        """Return the active PlatformIO platform instance.

        Returns:
            PioPlatform: The platform instance for the current build environment.
        """
        raise NotImplementedError

    def Replace(self, **kwargs: typing.Any) -> None:
        raise NotImplementedError

    def StringifyMacro(self, value: str) -> str:
        raise NotImplementedError

    def subst(self, key: str) -> str:
        raise NotImplementedError

    def VerboseAction(
        self,
        action: _ActionCallback | str,
        actstr: str,
    ) -> _Action:
        """Wrap an SCons action with a custom summary message when verbose mode is off.

        Parameters:
            action (_ActionCallback | str): The callback or shell command to execute.
            actstr (str): The status string displayed in the terminal.

        Returns:
            _Action: The wrapped SCons Action object.
        """
        raise NotImplementedError
