import http.client
import pathlib
import typing

from ..config.version import VERSION

if typing.TYPE_CHECKING:
    from ..components.types import Environment
    from ..kortlinje import Kortlinje


class Ota:
    NAME: typing.Final[str] = "OTA"
    project: "Kortlinje"

    def __init__(self, project: "Kortlinje") -> None:
        """Initialize the OTA manager with a project."""
        self.project = project

    def finalize(self) -> None:
        """
        Configure OTA upload settings, including the protocol and host-based port.
        """
        if (
            self.project.env.GetProjectOption("upload_protocol", None) == "custom"
            and not self.project.env.GetProjectOption("upload_port", None)
            and not self.project.env.subst("$UPLOAD_PORT")
        ):
            self.project.env.Replace(UPLOAD_PORT=f"{self.project.toml['device']['hostname']}.local")

    @staticmethod
    def post(env: "Environment", targets: list[str]) -> None:
        """Register the custom HTTP OTA upload handler."""
        if env.subst("$UPLOAD_PROTOCOL") != "custom":
            return
        if "nobuild" not in targets:
            firmware = env.File("$BUILD_DIR/${PROGNAME}.bin")
            env.Depends(
                "upload",
                firmware
                if firmware.has_builder()
                else env.ElfToBin("$BUILD_DIR/${PROGNAME}", env.File("$BUILD_DIR/${PROGNAME}.elf")),
            )
        env.Replace(UPLOADCMD=Ota._upload)

    @staticmethod
    def _upload(source: list[typing.Any], target: list[typing.Any], env: "Environment") -> int:
        static_bin = pathlib.Path(env.subst("$BUILD_DIR")) / f"{env.subst('$PROGNAME')}.bin"
        if not static_bin.is_file():
            print(f"Missing firmware binary: {static_bin}")
            return 1
        host = env.subst("$UPLOAD_PORT").strip().removeprefix("http://").rstrip("/")
        if not host:
            print("Missing upload_port for OTA upload.")
            return 1
        size = static_bin.stat().st_size
        conn = http.client.HTTPConnection(host, timeout=30)
        try:
            conn.putrequest("POST", "/ota")
            conn.putheader("Content-Type", "application/octet-stream")
            conn.putheader("Content-Length", str(size))
            conn.putheader("Connection", "close")
            conn.putheader("User-Agent", f"Kortlinje/{VERSION} (+https://github.com/VIPnytt/Kortlinje)")
            conn.endheaders()
            sent = 0
            try:
                with static_bin.open("rb") as stream:
                    while chunk := stream.read(2**12):
                        conn.send(chunk)
                        sent += len(chunk)
                        print(f"\rUploading {sent * 100 // size:3d}% ({sent}/{size} bytes)", end="", flush=True)
            except (BrokenPipeError, ConnectionResetError):
                pass
            print()
            res = conn.getresponse()
            res.read()
            if 200 <= res.status < 300:
                print(f"OTA upload complete ({res.status} {res.reason})")
                return 0
            print(f"OTA upload failed: HTTP {res.status} {res.reason}")
            return 1
        except (http.client.HTTPException, OSError) as err:
            print(f"\nOTA upload failed ({host}): {err}")
            return 1
        finally:
            conn.close()
