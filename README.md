# Computer System for Wi-Fi Security Auditing based on ESP32

This project is a Bachelor's diploma work developed for the National Technical University of Ukraine "Igor Sikorsky Kyiv Polytechnic Institute". It features a portable, autonomous, and high-performance embedded system designed for security auditing of IEEE 802.11 (Wi-Fi) networks.

[![C++20](https://img.shields.io/badge/Language-C%2B%2B20-blue.svg)](https://isocpp.org/)
[![ESP-IDF](https://img.shields.io/badge/Framework-ESP--IDF-orange.svg)](https://docs.espressif.com/)
[![FreeRTOS](https://img.shields.io/badge/OS-FreeRTOS-green.svg)](https://www.freertos.org/)

---

## Version 2 — Desktop Controller

The device itself was stripped down to a headless RF engine: no on-board menu, no
display driver. It now talks a small JSON command/event protocol over USB-serial,
and all control + visualization moved to a companion **Qt/QML desktop app**
(`gui/`) with its own neon "RF bench" UI kit (see [`gui/DESIGN_NOTES.md`](gui/DESIGN_NOTES.md)).

| Wi-Fi panel | Bluetooth panel |
|---|---|
| ![Wi-Fi controller panel](previews/screens/screenshot_wifi.png) | ![Bluetooth controller panel](previews/screens/screenshot_bluetooth.png) |

**Interface preview (simulated UI, offscreen-rendered — no live device data):**

![Desktop controller preview](previews/demo_v2.gif)

A higher-quality version is at [`previews/demo_v2.mp4`](previews/demo_v2.mp4).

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
    (`src/net/NetScanner.*`), IGTK replay and PMF-bypass attacks for 802.11w-protected
    networks.
*   Removed on-device pcap storage and RTC handling — capture and timestamping are
    now owned by the desktop controller, which simplified the firmware and freed
    flash/RAM for the new attack modules.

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

## Technical Algorithms
The system utilizes advanced multi-threaded processing to ensure high-performance auditing without packet loss.

### 1. Passive EAPOL Capture
![Algorithm for passive EAPOL frame capture](Resources/Diagrams/eapol_capture.png)

### 2. Global Deauthentication Attack
![Algorithm for global deauthentication attack](Resources/Diagrams/deauth_attack.png)

### 3. Beacon Spam (Network Stress Testing)
![Algorithm for fictitious network generation](Resources/Diagrams/beacon_spam.png)

### 4. Clientless PMKID Capture
![Algorithm for clientless PMKID capture](Resources/Diagrams/pmkid_capture.png)

---

## Key Features
*   **Passive Radio Monitoring:** Panoramic packet analysis and detection of hidden networks.
*   **Active Security Auditing:**
    *   **Deauthentication Attacks:** Targeted or broadcasted frame injection.
    *   **PMKID Capture:** Clientless recovery of network keys by exploiting RSN (802.11r) roaming vulnerabilities.
    *   **Beacon Spam:** Simulation of multiple fictitious APs to stress-test network management.
    *   **Evil Twin & Network Scanning:** Rogue AP cloning and active network reconnaissance.
    *   **IGTK Replay / PMF Bypass:** Attacks targeting 802.11w-protected management frames.
    *   **Bluetooth (optional):** BLE scan/spam/GATT, Classic BR/EDR inquiry, A2DP test playback.
*   **Desktop Controller GUI:** A Qt/QML application (`gui/`) renders live telemetry,
    AP/station lists and attack controls over USB-serial — the device itself is headless.
*   **Multithreaded Architecture:** Managed by **FreeRTOS**, ensuring independent execution of RF monitoring and attack generation on the device, in parallel with the desktop UI.

## Architecture & Design
The software is architected using modern **C++20 standards** with robust design patterns:
*   **Pattern-based Design:** Singleton pattern used for core modules (DeauthManager, WifiSniffer) to ensure safe, serialized access to hardware resources.
*   **Asynchronous Processing:** Use of FreeRTOS queues for non-blocking communication between the radio callback (promiscuous mode) and data analysis tasks.
*   **Efficient Memory Usage:** Utilization of 4MB PSRAM for high-speed packet buffering.
*   **Serial command/event protocol:** The device exposes its functionality as JSON
    commands/events over USB-serial (`src/comm/SerialProtocol.*`); any client speaking
    that protocol — not just the bundled Qt app — can drive it.

---
*Developed by Denys Manuilov (KV-21) | KPI Igor Sikorsky, 2026.*