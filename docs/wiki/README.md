# 💡 IKEA Kortlinje

Article number: `906.204.68`

## 📌 Diagrams

### LED panel diagram

```text
 display_sda1 ──────────┐
display_sclk1 ─────────┐│
               ┌───────┼┼────────────────────────┐
               │┌┴┴┴┴┴┴┴┴┴┴┴┴┴┴┐ U1       R31 ┌┴┐│
               │└┬┬┬┬┬┬┬┬┬┬┬┬┬┬┘              └┬┘│
               │                               └─┼─ audio_buzzer
               │  U2                             │
               │ ┌─┐                          B1 ┼ B1
               │ ┤ ├                          B2 ┼ B2
               │ ┤ ├                          B3 ┼ B3
               │ ┤ ├                          B4 ┼ B4
               │ ┤ ├                          B5 ┼ B5
               │ ┤ ├                             │
               │ ┤ ├    U3                     1 ┤
 display_sda2 ─┼─┤ ├   ┌─┐                     2 ┤
display_sclk2 ─┼─┤ ├   ┤ ├                     3 ┤
               │ ┤ ├   ┤ ├    U6               4 ┼─ BAT+
               │ ┤ ├   ┤ ├   ┌─┐                 │
               │ ┤ ├   ┤ ├   ┤ ├             VDD ┼─ 5.0 V DC
               │ ┤ ├   ┤ ├   ┤ ├   Q2  D43   GND ┼─ GND
               │ ┤ ├   ┤ ├   ┤ ├  ┌─┴─┐┌┴┐    CC ┼─ USB CC
               │ ┤ ├   ┤ ├   ┤ ├  └┬─┬┘└┬┘       │
               │ └─┘   ┤ ├   ┤ ├     └──┴────────┼─ ≤ 4.7 V DC
               │       ┤ ├   ┤ ├                 │
               ├ K1    ┤ ├   ┤ ├─────────────────┼─ climate_pdm
               ├ K2    ┤ ├   ┤ ├─────────────────┼─ climate_en
               ├ K3    ┤ ├   └─┘ R32 ┌─┐         │
               │       └─┘          ─┤ ├┬────────┼─ power_sense
 display_sda3 ─┼────────┐            └─┘│        │
display_sclk3 ─┼───────┐│        R33 ┌─┐│ Q3 ┌───┼─ light_sense
               │┌┴┴┴┴┴┴┴┴┴┴┴┴┴┴┐    ─┤ ├┘  ┌─┴─┐ │
               │└┬┬┬┬┬┬┬┬┬┬┬┬┬┬┘U4   └─┘   └┬─┬┘ │
               └─────────────────────────────────┘
```

### Buttons top diagram

```text
┌───┐
│ 1 ┼─ GND        [white]
│ 2 ┼─ button_top [red]
│ 3 ┼─ 3.3 V DC   [black]
└───┘
```

### Buttons rear diagram

```text
┌───┐
│ 1 ┼─ 3.3 V DC    [blue]
│ 2 ┼─ button_rear [black]
│ 3 ┼─ GND         [red]
│ 4 ┼─ BAT+        [white]
└───┘
```

### Leg diagram

```text
┌────┐
│ B1 ┼─ B1 [white]
│ B2 ┼─ B2 [red]
│ B3 ┼─ B3 [black]
│ B4 ┼─ B4 [blue]
│ B5 ┼─ B5 [yellow]
└────┘
```

### USB cable diagram

```text
──────┐
White ┼─ 5.0 V DC
Black ┼─ GND
Green ┼─ USB CC
──────┘
```

### RP2350 diagram

```text
┌──────┐
│ VBUS ├─ 5.0 V DC
│ VSYS ├─ ≤ 4.7 V DC
│  3V3 ├─ 3.3 V DC
│  GND ├─ GND
│      │
│  ADC ├─ button_top
│  ADC ├─ button_rear
│      │
│   GP ├─ audio_buzzer
│   GP ├─ display_sclk1
│   GP ├─ display_sclk2
│   GP ├─ display_sclk3
│   GP ├─ display_sda1
│   GP ├─ display_sda2
│   GP ├─ display_sda3
│   GP ├─ climate_en
│   GP ├─ climate_pdm
│   GP ├─ light_sense
│   GP ├─ power_sense
└──────┘              
```

## 🚀 Getting started

### Opening up

The back cover is held in place by 5 screws under the battery cover and two clips on the right side, which can be pried open with a flathead screwdriver or similar tool. Once the clips are released, lift off the back cover to access the PCB.

Desoldering the wiring harnesses from the main PCB is recommended for better access, as fine-pitch soldering is required. Thin, flexible wire (such as 30 AWG) makes routing inside the tight enclosure much easier.

### Removing the `U3` chip

The `U3` chip handles display outputs, buzzer output, button inputs, and light input, and must be removed so the RP2350 can take over these lines.

- With hot air:
  Heat the IC evenly and lift it off with tweezers once the solder flows.

- With a soldering iron:
  Because U3 is disposable and its pads are not required for the primary wiring, you can carefully cut the legs flush against the IC body with a sharp hobby blade or fine flush cutters, remove the body, and sweep the loose pin stubs off with an iron. This avoids lifting traces by prying.

### Wiring

Wire everything in accordance with the diagrams. Deferring the USB cable, buttons, and environmental sensors to the end keeps the board easier to handle while doing the fine-pitch joints.

#### Alternative wiring points (optional)

If you prefer not to solder directly to the `VK1640` legs or desolder the button harnesses, the following alternatives can be used instead of the primary points in the diagrams:

| Signal                           | Alternative point           | Notes                                                                                                                                                                              |
| -------------------------------- | --------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `display_sclk1` / `display_sda1` | `R1` / `R37`                | Series resistors beside `U1`. Solder to the resistor pads directly, or remove the resistors and use the flat left-hand (driver-facing) pads.                                       |
| `display_sclk2` / `display_sda2` | `R4` / `R12`                | Series resistors beside `U2` (same left-hand driver-facing pads).                                                                                                                  |
| `display_sclk3` / `display_sda3` | `R77` / `R78`               | Series resistors beside `U4` (same left-hand driver-facing pads).                                                                                                                  |
| `button_top` & 3.3 V DC          | Cut top harness mid-wire    | Route _red_ (`button_top`) and _black_ (3.3 V) to the RP2350; leave _white_ (`GND`) on the PCB and insulate the PCB-side cut ends.                                                 |
| `button_rear` & 3.3 V DC         | Cut rear harness mid-wire   | Route _black_ (`button_rear`) and _blue_ (3.3 V) to the RP2350; leave red (`GND`) and _white_ (`BAT+`) on the PCB and insulate the PCB-side cut ends.                              |
| `audio_buzzer`                   | Cut leg harness `B1` / `B2` | Fallback if `R31` is damaged: connect _red_ (`B2`) to GP and _white_ (`B1`) to `GND`, leaving `B3`–`B5` intact. Bypasses the onboard transistor driver, so output will be quieter. |
| Any `U3` signal                  | Empty `U3` pads             | Viable if `U3` was lifted cleanly with hot air (1.27 mm SOIC pitch).                                                                                                               |

## 🔧 Configuration

### Power and ground

- Connect `GND` to `GND`.
- Connect 5.0 V (`VBUS`) to `VDD`
- Connect ≤ 4.7 V (`VSYS`, after Scchottky diode) to `Q2` (source) and/or `D43` (left side).

> [!CAUTION]
> To prevent backfeeding, ensure only one power source is connected at a time.

### LED driver clock

Any GP pin _except ADC pins (not 5 V tolerant)_ can be used for the `VK1640` `SCLK` clock lines.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
display_sclk1 = 1
display_sclk2 = 2
display_sclk3 = 3
```

### LED driver data

Any GP pin _except ADC pins (not 5 V tolerant)_ can be used for the `VK1640` `DIN` data lines.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
display_sda1 = 4
display_sda2 = 5
display_sda3 = 6
```

### Buzzer

Any GP pin can be used for control signals to the buzzer.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
audio_buzzer = 7
```

### Environment sensor enable

Any GP pin can be used to activate the `U6` chip.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
climate_en = 8
```

### Environment sensor data

Any GP pin _except ADC pins (not 5 V tolerant)_ can be used to read temperature and humidity data from the `U6` chip.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
climate_pdm = 9
```

### Ambient light sensor

Any GP pin _except ADC pins (not 4 V tolerant)_ can be used to detect ambient light presence.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
light_sense = 10
```

### Power source detection

- `R32` and `R33` are interconnected on the right side, attach a wire to either of them.

Used to wake up the RP2350 from sleep when USB power is applied, and to put it back to sleep when switching to battery backup power.

Any GP pin _except ADC pins (not 4 V tolerant)_ can be used to detect the presence of USB power.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
power_sense = 11
```

### Snooze, brightness, cycle and alarm buttons

Any ADC pin can be used to detect button presses.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
button_top = 26
```

### Config, alarm, plus and minus buttons

Any ADC pin can be used to detect button presses.

Configure in [secrets.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml):

```toml
[pin]
button_rear = 27
```

## 🔗 Resources

A collection of external links for deeper exploration — provided for reference only and with no formal connection to this project.

- [GitHub: ikea-clock-lab](https://github.com/kobebeefg/ikea-clock-lab/blob/main/tutorial/README.md)
- [GitHub: KORTLINJE_CustomClock](https://github.com/kurogedelic/KORTLINJE_CustomClock/blob/claude/ledtest-release-prep-0cqapu/README.md)
- [Hackaday: Another IKEA Product Yields An LED Matrix](https://hackaday.com/2026/10/10/another-ikea-product-yields-an-led-matrix/)
- [IKEA: KORTLINJE](https://www.ikea.com/se/en/p/kortlinje-alarm-clock-with-hygro-thermometer-red-90620468/)
- [RevSpace forum: ikea kortlinje klok hacken](https://forum.revspace.nl/t/ikea-kortlinje-klok-hacken/1129)
