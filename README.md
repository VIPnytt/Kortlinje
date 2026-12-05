# 💡 Kortlinje

**Kortlinje** is an open-source firmware built from the ground up for the _IKEA Kortlinje_ LED display alarm clock. It turns the stock clock into a Wi-Fi-connected smart display with a local web interface, smart-home integrations, and dozens of custom display modes—while keeping its core bedside functionality intact.

## 📋 Table of Contents

- [Features](#-features)
- [Hardware & Modding](#️-hardware--modding)
- [Getting Started & Configuration](#️-getting-started--configuration)
- [Connectivity & API](#-connectivity--api)
- [Contributing & Support](#-contributing--support)

## ✨ Features

- **30 display modes**: Time and date, live weather, animations, autonomous games, scrolling text, and live matrix streaming.
- **Full onboard hardware support**:
  - Alarm clock with repeating timers and snooze
  - Live temperature and humidity readings
  - Ambient light sensor
  - 8-step display brightness control
  - Dual-rail power management (USB-C primary with AAA backup)
- **Web UI**: Responsive browser-based interface with a live display preview, interactive controls, and device settings.
- **Smart-home & local APIs**: Native integration with Home Assistant, Alexa, and BTHome, alongside local APIs for custom scripts and automation hubs.

## ⚙️ Hardware & Modding

Kortlinje is engineered around the stock clock's internals rather than adapting a generic firmware:

- **Built from the ground up**: Custom low-level drivers written specifically for the Kortlinje board deliver factory-grade responsiveness and reliability.
- **No extra circuitry**: Native 5 V-tolerant logic interfaces directly with the display drivers, sensors, buzzer, and buttons; no level shifters or circuit workarounds required.
- **Every component utilized**: Keeps all stock hardware working natively, including the climate and ambient light sensors and dual-rail AAA battery backup.

To make this possible, Kortlinje targets the **RP2350** architecture with Wi-Fi support (such as the _Raspberry Pi Pico 2 W_).

Modding the clock requires disconnecting the stock MCU and soldering jumper wires to the internal display drivers, button resistor ladders, buzzer, and onboard sensors. See the [Wiki](https://github.com/VIPnytt/Kortlinje/wiki) for step-by-step instructions, pinouts, and wiring diagrams.

## 🏗️ Getting Started & Configuration

### Prerequisites

This project uses [PlatformIO](https://platformio.org/) for building and uploading. It supports most major IDEs and editors via [integrations](https://platformio.org/install/integration), and is also available as a standalone CLI.

### 1. Configuration

Copy [secrets.template.toml](https://github.com/VIPnytt/Kortlinje/blob/main/secrets.template.toml) to `secrets.toml` (auto-created on first build if missing) and add your Wi-Fi credentials and local preferences.

### 2. Build and Flash

Connect your RP2350 board, then run the **Upload** task in your editor (or `pio run -t upload` from the command line) to compile and flash the firmware.

> [!TIP]
> **Wi-Fi Fallback:** Hold the rear cogwheel button while powering on to start a hotspot and configure Wi-Fi credentials via the Web UI.

## 🤖 Connectivity & API

Once flashed, Kortlinje integrates directly into your local network and smart-home ecosystem:

- **Home Assistant**: Native MQTT discovery for automatic setup of device controls and sensor telemetry.
- **Alexa**: App and voice control for display power and brightness.
- **BTHome**: Bluetooth LE advertising of temperature and humidity for mobile apps and smart-home hubs.
- **Unified API**: Bidirectional control and telemetry over HTTP REST, MQTT, and WebSocket, with Server-Sent Events (SSE) for live state streaming.

## 🤝 Contributing & Support

Kortlinje is built by makers, for makers. If you've built a unit or are looking to tinker:

- **Bugs & Issues**: Encountered unexpected behavior or a hardware edge case? Please open an [issue](https://github.com/VIPnytt/Kortlinje/issues).
- **Ideas & Discussions**: Want to share wiring tips, suggest features, or show off your build? Join the [discussions](https://github.com/VIPnytt/Kortlinje/discussions).
