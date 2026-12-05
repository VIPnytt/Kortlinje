import pathlib
import shutil
import subprocess
import typing

if typing.TYPE_CHECKING:
    from .types import Environment, Node


class LibPico:
    MEMBER_NAME: typing.Final[str] = "time.c.o"
    env: "Environment"
    _ar_exe: pathlib.Path

    def __init__(self, env: "Environment") -> None:
        self.env = env
        toolchain_dir = self._package_dir("toolchain-rp2040-earlephilhower")
        ar_name = "arm-none-eabi-ar.exe" if env["PLATFORM"] == "win32" else "arm-none-eabi-ar"
        self._ar_exe = toolchain_dir / "bin" / ar_name

    def post(self) -> None:
        if self._define("PICO_TIME_DEFAULT_ALARM_POOL_MAX_TIMERS") is None:
            return
        framework_dir = self._package_dir("framework-arduinopico")
        chip = str(self.env.BoardConfig().get("build.mcu"))
        orig_libpico = framework_dir / "lib" / chip / "libpico.a"
        time_c = framework_dir / "pico-sdk" / "src" / "common" / "pico_time" / "time.c"
        time_adapter_inc = framework_dir / "pico-sdk" / "src" / "rp2_common" / "pico_time_adapter" / "include"
        c_env = self.env.Clone()
        c_env.Append(CPPPATH=[str(time_adapter_inc)])
        build_dir = pathlib.Path(self.env.subst("$BUILD_DIR"))
        time_obj = c_env.Object(str(build_dir / "pico_override" / self.MEMBER_NAME), str(time_c))
        patched_libpico = self.env.Command(
            str(build_dir / "libpico.a"),
            [str(orig_libpico), *time_obj],
            self.env.Action(self._patch, "Patching local libpico.a"),
        )
        replaced = False
        for key in ("LIBS", "LINKFLAGS"):
            updated: list[typing.Any] = []
            for item in self.env.get(key, []):
                if str(item).endswith("libpico.a"):
                    updated.append(patched_libpico[0])
                    replaced = True
                else:
                    updated.append(item)
            self.env[key] = updated
        if not replaced:
            raise RuntimeError("libpico.a not found in LIBS or LINKFLAGS")
        self.env.Depends("$BUILD_DIR/${PROGNAME}.elf", patched_libpico)

    def _define(self, name: str) -> str | int | None:
        for item in self.env.get("CPPDEFINES", []):
            if isinstance(item, tuple) and len(item) == 2 and item[0] == name:
                return item[1]
            if isinstance(item, str) and item.startswith(f"{name}="):
                return item.split("=", 1)[1]
        return None

    def _package_dir(self, name: str) -> pathlib.Path:
        path = self.env.PioPlatform().get_package_dir(name)
        if path is None:
            raise RuntimeError(f"PlatformIO package {name!r} not found")
        return pathlib.Path(path)

    def _patch(self, target: "list[Node]", source: "list[Node]", env: "Environment") -> int:
        src_archive, new_obj, dst_archive = str(source[0]), str(source[1]), str(target[0])
        members = subprocess.run(
            [str(self._ar_exe), "t", src_archive],
            capture_output=True,
            text=True,
            check=True,
        ).stdout.splitlines()
        if self.MEMBER_NAME not in members:
            raise RuntimeError(f"{self.MEMBER_NAME} not found in {src_archive}")
        shutil.copy2(src_archive, dst_archive)
        subprocess.run([str(self._ar_exe), "rs", dst_archive, new_obj], check=True)
        return 0
