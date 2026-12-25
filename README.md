# Computer System for Wi-Fi Security Auditing based on ESP32

**🇬🇧 English · [🇷🇺 Русский](README.ru.md)**

This project is a Bachelor's diploma work developed for the National Technical University of Ukraine "Igor Sikorsky Kyiv Polytechnic Institute". It features a portable, autonomous, and high-performance embedded system designed for security auditing of IEEE 802.11 (Wi-Fi) networks.

[![C++20](https://img.shields.io/badge/Language-C%2B%2B20-blue.svg)](https://isocpp.org/)
[![ESP-IDF](https://img.shields.io/badge/Framework-ESP--IDF-orange.svg)](https://docs.espressif.com/)
[![FreeRTOS](https://img.shields.io/badge/OS-FreeRTOS-green.svg)](https://www.freertos.org/)
[![Qt 6](https://img.shields.io/badge/Desktop%20GUI-Qt%206-41cd52.svg)](https://www.qt.io/)

---

## Version 2 — Desktop Controller

The device itself was stripped down to a headless RF engine: no on-board menu, no
display driver. It now talks a small JSON command/event protocol over USB-serial,
and all control + visualization moved to a companion **Qt/QML desktop app**
(`gui/`) with its own neon "RF bench" UI kit (see [`gui/DESIGN_NOTES.md`](gui/DESIGN_NOTES.md)).

| Wi-Fi panel | Bluetooth panel |
|---|---|
| ![Wi-Fi controller panel](previews/screens/screenshot_wifi.png) | ![Bluetooth controller panel](previews/screens/screenshot_bluetooth.png) |

**What's new on top of the original diploma build:**
*   **Qt/QML desktop controller** — connects over USB-serial, renders live AP/station
    lists, signal bars, capture/telemetry counters and a target panel, with no
    screen or buttons required on the device itself.
*   **JSON serial protocol** replacing the old on-device menu/display stack —
    see [`src/comm/SerialProtocol.*`](src/comm/SerialProtocol.cpp).
*   **Bluetooth module** (optional, build-flag gated — see
    [`BLUETOOTH_SETUP.md`](BLUETOOTH_SETUP.md)): BLE scanning, advertisement
    spam, GATT client, Classic BR/EDR inquiry, and A2DP-source test playback —
    exposed in the GUI's Bluetooth panel.
*   **New Wi-Fi modules:** Evil Twin AP (`src/net/EvilTwin.*`), network scanner
    (`src/net/NetScanner.*`), IGTK replay and PMF-bypass checks for 802.11w-protected
    networks.
*   Removed on-device pcap storage and RTC handling — capture and timestamping are
    now owned by the desktop controller, which simplified the firmware and freed
    flash/RAM for the new modules.

### Version 1 — Original Diploma Demo
The video below shows the original, display-equipped version of the device (the
one submitted for the diploma): on-board LovyanGFX menu, no desktop app.

[![Click to watch the v1 demo](Resources/images/video_thumbnail.png)](https://www.youtube.com/watch?v=LeNbDbR3qGY)

Access the full technical report (Explanatory Note):
[**Full Explanatory Note (Diploma Report)**](Resources/Thesis.pdf)

### Appendices
*   [**Appendix E:** Presentation - Diploma Project](Resources/Docs/Presentation.pdf)
*   [**Appendix A:** Structural Electrical Diagram (ІАЛЦ.467200.005 E1)](Resources/Docs/Appendix_A.pdf)
*   [**Appendix B:** Schematic Electrical Diagram (ІАЛЦ.467200.006 E3)](Resources/Docs/Appendix_B.pdf)
*   [**Appendix C:** Software Architecture (Class Diagram) (ІАЛЦ.467200.007 Д1)](Resources/Docs/Appendix_C.pdf)
*   [**Appendix D:** Navigation & GUI Algorithm (ІАЛЦ.467200.008 Д2)](Resources/Docs/Appendix_D.pdf)

> Note: Appendices A–D and the report describe the original (v1) on-device
> architecture; the desktop controller above is a post-diploma addition.

---

## How It Works — Overview

A conceptual, high-level look at the four audit capabilities, independent of
implementation detail:

<table>
<tr><td width="50%">

![Passive radio monitoring](Resources/Diagrams/animated/concept_passive_monitoring.svg)

</td><td width="50%">

![Network resilience test](Resources/Diagrams/animated/concept_resilience_test.svg)

</td></tr>
<tr><td width="50%">

![Broadcast stress test](Resources/Diagrams/animated/concept_broadcast_stress_test.svg)

</td><td width="50%">

![Key exchange check](Resources/Diagrams/animated/concept_key_exchange_check.svg)

</td></tr>
</table>

---

## Key Features
*   **Passive Radio Monitoring:** Panoramic packet analysis and detection of hidden networks.
*   **Active Security Auditing:**
    *   **Deauthentication Testing:** Checks how a network and its clients handle standard 802.11 management frames.
    *   **PMKID-style Key Exchange Check:** Clientless test of a password's offline cracking resistance.
    *   **Beacon Spam:** Broadcast-stress testing of nearby devices' network discovery.
    *   **Evil Twin & Network Scanning:** Rogue AP cloning and active network reconnaissance.
    *   **IGTK Replay / PMF Bypass:** Checks targeting 802.11w-protected management frames.
    *   **Bluetooth (optional):** BLE scan/spam/GATT, Classic BR/EDR inquiry, A2DP test playback.
*   **Desktop Controller GUI:** A Qt/QML application (`gui/`) renders live telemetry,
    AP/station lists and test controls over USB-serial — the device itself is headless.
*   **Multithreaded Architecture:** Managed by **FreeRTOS**, ensuring independent execution of RF monitoring and test traffic generation on the device, in parallel with the desktop UI.

## Architecture & Design
The software is architected using modern **C++20 standards** with robust design patterns:
*   **Pattern-based Design:** Singleton pattern used for core modules (DeauthManager, WifiSniffer) to ensure safe, serialized access to hardware resources.
*   **Asynchronous Processing:** Use of FreeRTOS queues for non-blocking communication between the radio callback (promiscuous mode) and data analysis tasks.
*   **Efficient Memory Usage:** Utilization of 4MB PSRAM for high-speed packet buffering.
*   **Serial command/event protocol:** The device exposes its functionality as JSON
    commands/events over USB-serial (`src/comm/SerialProtocol.*`); any client speaking
    that protocol — not just the bundled Qt app — can drive it.

---

> This tool is intended for auditing networks and devices you own or are
> explicitly authorized to test. Lawful use is the operator's responsibility.

*Developed by Denys Manuilov (KV-21) | KPI Igor Sikorsky, 2026.*
