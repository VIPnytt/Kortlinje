import json
import logging
import pathlib
import typing

from .config.version import VERSION

if typing.TYPE_CHECKING:
    from .kortlinje import Kortlinje


class Firmware:
    NAME: typing.Literal["Firmware"] = "Firmware"
    path: typing.Final[pathlib.Path] = pathlib.Path("firmware")
    project: "Kortlinje"

    def __init__(self, project: "Kortlinje") -> None:
        """Initialize the firmware component with its parent project and component path."""
        self.project = project

    def configure(self) -> None:
        if self.project.certificate:
            self.project.certificate.add_host("github.com")
        units = {
            "K": "TEMPERATURE_KELVIN",
            "°C": "TEMPERATURE_CELSIUS",
            "°F": "TEMPERATURE_FAHRENHEIT",
        }
        device = self.project.toml.setdefault("device", {})
        unit = device.get("temperature_unit")
        if unit not in units:
            if unit is not None:
                logging.getLogger(__name__).warning(
                    "device.temperature_unit %r is unsupported. Valid values are '°C', '°F' and 'K'.",
                    unit,
                )
            unit = "°C"
            device["temperature_unit"] = unit

    def finalize(self) -> None:
        """Generate the C++ configuration header from TOML options."""
        self.project.env.Append(
            BUILD_FLAGS=[
                "-DARDUINOJSON_ENABLE_ARDUINO_PRINT=0",
                "-DARDUINOJSON_ENABLE_ARDUINO_STREAM=0",
                "-DARDUINOJSON_ENABLE_ARDUINO_STRING=0",
                "-DARDUINOJSON_ENABLE_PROGMEM=0",
                "-std=gnu++26",
            ],
            BUILD_UNFLAGS=[
                "-std=gnu++23",
                "-std=gnu++2c",
            ],
            SRC_BUILD_FLAGS=[
                "-freflection",
            ],
        )
        secrets_lines: list[str] = [
            "#pragma once",
            "",
            "#include <pico/types.h>",
            "#include <string_view>",
        ]
        for section, options in sorted(self.project.toml.items()):
            if not isinstance(options, dict):
                continue
            members: list[str] = []
            for key, value in sorted(options.items()):
                if value is None:
                    continue
                if isinstance(value, bool):
                    cpp_type = "bool"
                    cpp_value = "true" if value else "false"
                elif isinstance(value, int) and value >= 0:
                    cpp_type = "uint"
                    cpp_value = f"{value!s}U"
                elif isinstance(value, int):
                    cpp_type = "int"
                    cpp_value = str(value)
                elif isinstance(value, float):
                    cpp_type = "float"
                    cpp_value = str(value)
                else:
                    cpp_type = "std::string_view"
                    cpp_value = json.dumps(str(value), ensure_ascii=False)
                members.append(f"inline constexpr {cpp_type} {key}{{{cpp_value}}};")
            if members:
                secrets_lines.extend(
                    [
                        "",
                        f"namespace Kortlinje::{section}",
                        "{",
                        *members,
                        f"}} // namespace Kortlinje::{section}",
                    ]
                )
        secrets_content = "\n".join(secrets_lines) + "\n"
        secrets_path = self.path / "include" / "constants" / "secrets.h"
        if not secrets_path.is_file() or secrets_path.read_text(encoding="utf-8") != secrets_content:
            secrets_path.write_text(secrets_content, encoding="utf-8")
        version_path = self.path / "include" / "constants" / "Kortlinje.h"
        version_content = (
            "\n".join(
                [
                    "#pragma once",
                    "",
                    "#include <string_view>",
                    "",
                    "namespace Kortlinje",
                    "{",
                    f'inline constexpr std::string_view version{{"{VERSION}"}};',
                    "} // namespace Kortlinje",
                ]
            )
            + "\n"
        )
        if not version_path.is_file() or version_path.read_text(encoding="utf-8") != version_content:
            version_path.write_text(version_content, encoding="utf-8")

    @staticmethod
    def clean() -> None:
        """Remove generated PIO and configuration header files from the project."""
        for file in (
            Firmware.path / "include" / "constants" / "Kortlinje.h",
            Firmware.path / "include" / "constants" / "secrets.h",
            *(Firmware.path / "src" / "pio").glob("*.pio.h"),
        ):
            if file.is_file():
                file.unlink()
                print(f"Removing {file}")
