# 💡 Kortlinje

**Kortlinje** is an open-source mod and custom firmware for the _IKEA Kortlinje_ LED alarm clock. It turns the stock clock into a Wi-Fi-connected smart display with a web interface, smart-home integrations, and dozens of display modes; while keeping its original bedside functionality intact.

## 📋 Table of Contents

- [Features](#-features)
- [Hardware & Modding](#️-hardware--modding)
- [Getting Started & Configuration](#️-getting-started--configuration)
- [Connectivity & API](#-connectivity--api)
- [Contributing & Support](#-contributing--support)

## ✨ Features

- **30 display modes**: Time and date, local weather, animations, autonomous games, scrolling text, and live matrix streaming.
- **Full onboard hardware support**:
  - Alarm clock with repeating timers and snooze
  - Temperature and humidity readings
  - Ambient light sensor
  - 8-step display brightness control
  - USB-C power with AAA battery backup
- **Web UI**: Built-in browser interface with a live display preview, interactive controls, and device settings.
- **Smart-home & local APIs**: Works out of the box with Home Assistant, Alexa, and BTHome, alongside local APIs for custom scripts and automation hubs.

## ⚙️ Hardware & Modding

Kortlinje runs on an **RP2350** board with Wi-Fi (such as the _Raspberry Pi Pico 2 W_), a direct match for the internal electronics:

- **Purpose-built**: Built-in Programmable I/O (PIO) lets custom hardware drivers run the display, sensors, and alarm independently in silicon for smooth, factory-grade reliability.
- **No extra circuitry**: Native 5 V-tolerant inputs connect directly to the sensors and power detection; no level shifters required.
- **Nothing left unused**: Keeps every original feature working, from climate and ambient light sensing to AAA battery backup; no RTC module needed.

Modding the clock requires removing the main MCU chip and soldering wires to the display drivers, buttons, buzzer, and onboard sensors. See the [Wiki](https://github.com/VIPnytt/Kortlinje/wiki) for step-by-step instructions, pinouts, and wiring diagrams.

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

Once flashed, Kortlinje integrates directly into your local network and smart-home setup:

- **Home Assistant**: Full control of the display, modes, and sensors; ready out of the box via MQTT.
- **Alexa**: App and voice control for display power and brightness.
- **BTHome**: Temperature and humidity readings over Bluetooth for apps and smart-home hubs.
- **Unified API**: Two-way control and status reporting over HTTP REST, MQTT, and WebSocket, plus Server-Sent Events (SSE) for live state streaming.

## 🤝 Contributing & Support

Kortlinje is built by makers, for makers. Whether you've modded a unit or are just getting started:

- **Bugs & Issues**: Found a bug or a hardware quirk? Open an [issue](https://github.com/VIPnytt/Kortlinje/issues).
- **Ideas & Discussions**: Want to share wiring tips, suggest features, or show off your build? Join the [discussions](https://github.com/VIPnytt/Kortlinje/discussions).
