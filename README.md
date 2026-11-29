# Shadowcr3 Relay

**An encrypted push-to-talk radio pair built on ESP32 and nRF24L01+ modules. It operates without Wi-Fi, mobile networks or the internet.**

![MCU](https://img.shields.io/badge/MCU-ESP32-E7352C?style=flat-square)
![Radio](https://img.shields.io/badge/Radio-nRF24L01%2B-1f6feb?style=flat-square)
![Toolchain](https://img.shields.io/badge/Toolchain-Arduino%20IDE-00979D?style=flat-square)
![Cryptography](https://img.shields.io/badge/Cryptography-AES--128%20%2B%20HMAC--SHA256-2ea043?style=flat-square)

[Overview](#overview) | [Operating principle](#operating-principle) | [Hardware](#hardware) | [Installation](#installation) | [Pairing](#pairing) | [Security](#security) | [Configuration](#configuration) | [Troubleshooting](#troubleshooting)

---

## Overview

Two identical units form a half-duplex voice link. The operator holds a button to transmit and releases it to listen. Audio is digitised, compressed, encrypted and sent directly between the units on the 2.4 GHz band. The design target is intelligible, low-bandwidth voice with an end-to-end delay of about 30 ms.

| Feature | Description |
|---|---|
| Encryption and authentication | AES-128-CTR with an HMAC-SHA256 tag on every packet. Forged, modified and replayed packets are discarded. |
| Fail-closed pairing | A unit without a key keeps its radio off and refuses to transmit. Keys are entered over the serial port and are never part of the source code or of the release binaries. |
| Loss tolerance | Every audio frame is sent in two consecutive packets, so the loss of a single packet causes no audible damage. |
| Voice processing | 8 kHz sampling, 4-bit ADPCM (32 kbit/s), 200 Hz high-pass filter, jitter buffer and concealment of lost frames. |
| Operator feedback | End-of-transmission beep, volume buttons with the setting saved to flash, optional low-battery warning. |
| Host-side verification | Cryptographic test vectors, attack scenarios, a lossy-link simulation and the command parser are tested on a PC. |

**Status.** Firmware version 1 is complete and has passed the host-side test suite. Hardware bring-up and range measurements are in progress; no field range figures are claimed in this document.

---

## Operating principle

The signal path is symmetrical. Each stage on the transmit side has a matching stage on the receive side.

| Stage | Transmit | Receive |
|---|---|---|
| Analog interface | Microphone, ADC at 8 kHz | DAC at 8 kHz, amplifier, speaker |
| Conditioning | DC removal and 200 Hz high-pass filter | Volume scaling |
| Coding | IMA ADPCM, 20-sample frames (2.5 ms) | ADPCM decoding |
| Framing | Two consecutive frames per packet | Recovery of a missing frame from the redundant copy |
| Protection | AES-128-CTR encryption, 32-bit HMAC tag | Epoch and counter check, tag verification, decryption |
| Transport | nRF24L01+, 400 packets per second | nRF24L01+ |
| Timing | None | 25 ms jitter buffer, concealment of lost frames |

**Packet format (32 bytes)**

| Bytes | Field | Size | Content |
|---|---|---|---|
| 0-1 | Epoch | 2 | Transmitter boot counter, stored in flash |
| 2-4 | Counter | 3 | Per-epoch packet counter |
| 5-7 | Codec state | 3 | ADPCM predictor and step index (encrypted) |
| 8-17 | Frame n-1 | 10 | Previous frame data (encrypted) |
| 18-27 | Frame n | 10 | Current frame data (encrypted) |
| 28-31 | Tag | 4 | HMAC-SHA256 over bytes 0-27, truncated |

- **Redundancy.** Each packet carries frame n-1 and frame n under one shared codec header. If a packet is lost, its frame is recovered from the next packet. In simulation, 20% random packet loss leaves 3.6% of frames lost (theoretical p squared: 4%).
- **Epoch.** The counter restarts at zero on every boot. The transmitter stores its epoch in flash before the first packet is sent, so an encryption nonce is never repeated, including across power interruptions.
- **No acknowledgements.** Audio that arrives late has no value, so nothing is retransmitted. The sender therefore receives no confirmation that its audio was heard.

---

## Hardware

Two identical units are required. The table lists the parts for one unit.

| Part | Notes |
|---|---|
| ESP32 development board, 30-pin | Classic ESP32 only. The on-chip DAC on GPIO25 is required, and the S2, S3 and C3 variants do not have it. |
| nRF24L01+ module | The PA+LNA version with an SMA antenna is suitable. Fit a 10-100 uF capacitor across its VCC and GND pins. Keep the antenna connected while transmitting. |
| Microphone | MAX9814 module (automatic gain control), or the [discrete microphone circuit](#discrete-microphone-circuit). |
| Audio amplifier | PAM8403 module (one channel used) or PAM8302A. |
| Speaker | 8 ohm, 0.5-1 W, 23-50 mm. |
| Power | Protected TP4056 charger board, 3.7 V LiPo cell (500-1000 mAh), MT3608 boost converter set to 5.0 V, power switch. |
| Buttons | One push-to-talk button. Two optional volume buttons. |
| Passives | 1 kohm x2, 47 nF x2, 10 uF, and 100 kohm x2 for the optional battery monitor. |

### Wiring

**Radio**

| nRF24L01+ | ESP32 |
|---|---|
| GND | GND |
| VCC | 3V3 |
| CE | D4 |
| CSN | D5 |
| SCK | D18 |
| MOSI | D23 |
| MISO | D19 |
| IRQ | Not connected |

**Audio, buttons and monitoring**

| Function | Connection |
|---|---|
| Microphone supply | VDD to 3V3, GND to GND |
| Microphone signal | OUT to 1 kohm to D34. A 47 nF capacitor from D34 to GND forms the anti-aliasing filter. |
| MAX9814 gain | GAIN pin to 3V3 (40 dB), suitable for close-range speech |
| Speaker drive | D25 to 1 kohm to node X. X to 47 nF to GND. X to 10 uF (positive side toward X) to the amplifier input. |
| Amplifier supply | Amplifier 5V to the 5 V rail, amplifier GND to GND |
| Speaker | Amplifier OUT+ and OUT- to the speaker. Neither speaker terminal is connected to ground. |
| Push-to-talk | D27 to GND through the switch |
| Volume up, volume down (optional) | D32 to GND, D33 to GND, each through a switch |
| Battery monitor (optional) | Battery positive to 100 kohm to D35, and D35 to 100 kohm to GND |
| Status LED | On-board LED, GPIO2 |

**Power chain**

| From | To |
|---|---|
| USB charger | TP4056 input |
| LiPo cell | TP4056 B+ and B- |
| TP4056 OUT+ | Power switch, then MT3608 input |
| MT3608 output (5.0 V) | ESP32 VIN and amplifier 5V |
| ESP32 3V3 pin | nRF24L01+ VCC and microphone VDD |
| All grounds | Common |

**Precautions**

- Never connect battery voltage to the ESP32 3V3 pin. Its limit is approximately 3.6 V.
- Set the MT3608 output to 5.0 V with a multimeter before connecting any load.
- Use a TP4056 board that includes the battery protection circuit.
- Do not connect the ESP32 USB port while the boost converter also powers VIN. Flash the unit with the battery switch off.

### Discrete microphone circuit

A low-cost alternative to the MAX9814 uses an electret capsule and one BC547 transistor. MICVCC denotes the filtered supply node.

| Component | Connection |
|---|---|
| 100 ohm resistor | Between 3V3 and MICVCC |
| 100 uF capacitor | Between MICVCC and GND |
| 2.2 kohm resistor | Between MICVCC and the capsule positive terminal |
| Electret capsule | Positive terminal to the 2.2 kohm resistor, negative (metal case) to GND |
| 1 uF capacitor | Positive side to the capsule positive terminal, negative side to the BC547 base |
| 10 kohm resistor | Between MICVCC and the BC547 collector |
| 1 Mohm resistor | Between the BC547 collector and the BC547 base |
| BC547 emitter | GND |
| 1 kohm resistor | Between the BC547 collector and D34 |
| 47 nF capacitor | Between D34 and GND |

With power applied, the collector voltage should be approximately 1.5 V. If it exceeds 2.4 V, replace the 1 Mohm resistor with 680 kohm. If it is below 0.8 V, replace it with 1.5 Mohm. Expect more noise than with the MAX9814 and speak 3-5 cm from the capsule.

---

## Installation

Two methods are available. Either one produces the same firmware behaviour.

### Option A: pre-built binary

Download the files from the [Releases page](https://github.com/shadowcr3/Shadowcr3-Relay/releases).

| File | Purpose | Flash address |
|---|---|---|
| `relay.merged.bin` | Complete image for first-time installation | `0x0` |
| `relay.app.bin` | Application only, for updating an already installed unit | `0x10000` |
| `SHA256SUMS.txt` | Checksums for all files above | Not flashed |

The release notes state the Arduino board package version and settings used for the build. The binaries are built for the ESP32 Dev Module with its default partition scheme and contain no key material.

**1. Verify the download**

```bash
sha256sum -c SHA256SUMS.txt                      # Linux, macOS
```
```powershell
Get-FileHash relay.merged.bin -Algorithm SHA256   # Windows PowerShell; compare with SHA256SUMS.txt
```

**2. Install the flashing tool** (requires Python 3)

```bash
pip install esptool
```

**3. Flash a new unit**

```bash
python -m esptool --chip esp32 --port COM3 --baud 460800 write_flash 0x0 relay.merged.bin
```

Replace `COM3` with the unit's serial port (for example `/dev/ttyUSB0` on Linux). If the tool reports that it cannot connect, hold the BOOT button on the board while the message "Connecting..." is displayed.

**4. Update an installed unit**

```bash
python -m esptool --chip esp32 --port COM3 --baud 460800 write_flash 0x10000 relay.app.bin
```

The application-only file preserves the stored key and the nonce counters.

> **Important.** Flashing `relay.merged.bin` overwrites the settings area and therefore erases the stored key and nonce counters. The same applies to any full flash erase. After such an operation, **generate and enter a new key**. Re-entering the previous key would repeat encryption nonces that have already been used on air. See [Pairing](#pairing) and [SECURITY.md](SECURITY.md).

**5. Confirm**

Open a serial monitor at 115200 baud. The unit prints `Shadowcr3 Relay v1 (secure)` followed by `NOT PAIRED`. Proceed to [Pairing](#pairing).

### Option B: build from source

```bash
git clone https://github.com/shadowcr3/Shadowcr3-Relay.git
```

1. Install the Arduino IDE 2.x and the **esp32** board package by Espressif.
2. Install the **RF24** library by TMRh20 from the Library Manager.
3. Open `relay.ino` in the Arduino IDE. 
4. Select the board **ESP32 Dev Module**, then upload.
5. Open the serial monitor at 115200 baud with the line ending set to **Newline**.

No additional cryptography library is needed. The firmware uses mbedtls from the board package when it is available and a built-in implementation otherwise. The start-up banner reports which one is in use.


---

## Pairing

A new unit is silent by design: its radio is off, the LED blinks rapidly and the serial port reports `NOT PAIRED`.

```text
# On a trusted PC, generate a 128-bit key:
openssl rand -hex 16

# Unit 1:
key set <32 hexadecimal characters> a

# Unit 2, with the identical key:
key set <the same 32 hexadecimal characters> b

# On both units, the fp= value must be identical:
status
```

Clear the terminal history afterwards. Hold the push-to-talk button to transmit.

| Command | Function |
|---|---|
| `help` | List the commands |
| `status` | Show pairing state, role, key fingerprint, epochs and flash-encryption state |
| `key set <hex> <a\|b>` | Store the key and the role of this unit |
| `key gen` | Generate a random key (role a) and print the line to enter on the other unit |
| `key clear` | Erase the key and silence the radio |

Commands are refused while the unit is transmitting or receiving.

---

## Security

| Threat | Countermeasure |
|---|---|
| Eavesdropping | AES-128-CTR, a unique nonce per packet, and a separate key for each direction |
| Forged or injected packets | HMAC-SHA256 tag (32 bits) verified in constant time |
| Replay | Strictly increasing counter, persisted epoch, rejection of older epochs |
| Reflection of a unit's own packets | The two directions use independent keys |
| Unpaired unit | Radio powered down and transmission refused |
| Probing of the link | `bad=` and `replay=` counters and an audible alarm at 50 or more invalid packets per second |
| Key disclosure through source code | No key in the source or the binaries. The key is entered over serial and the RF address is derived from it |

**Limitations.** Jamming and traffic analysis are not defeated. The authentication tag is 32 bits, a compromise imposed by the 32-byte payload. There is no forward secrecy. Without flash encryption the key can be read from the chip over USB. The protocol is a composition of standard components but has not been independently audited. Consult [SECURITY.md](SECURITY.md) for the complete threat model and the hardening checklist before relying on the system for anything sensitive.

---

## Configuration

All settings are in [`relay_config.h`](relay_config.h).

| Symptom | Adjustment |
|---|---|
| Insufficient range | Set `RF_DATA_RATE_KBPS` to 250 (about 12 dB better sensitivity than 2 Mbit/s, at roughly 58% transmit duty), then raise `RF_PA_LEVEL` |
| Distortion at short range with PA+LNA modules | Set `RF_PA_LEVEL` to 0 or 1 |
| Frequent dropouts (`lost=` increasing) | Change `RF_CHANNEL` (70-83) and check the capacitor on the nRF24L01+ supply |
| Audio too quiet or clipping | Adjust `MIC_GAIN_X8` and `DEFAULT_VOLUME` |
| Battery gauge required | Build the 100 kohm divider, then set `RELAY_ENABLE_BATTERY_MONITOR` to 1 |

Changing a setting requires building from source (Option B).

**Serial statistics.** The unit prints a status line every two seconds while idle:
`[RX] tx= rx= rec= lost= drop= bursts= bad= replay= ovr= vol= bat= rst=`

| Field | Meaning |
|---|---|
| `rec` | Frames recovered from the redundant copy |
| `lost` | Frames lost and concealed |
| `bad`, `replay` | Packets that failed authentication or were stale. A rapid increase indicates another transmitter using the same address |
| `ovr` | Audio sample ticks missed by the CPU (indicates an ADC that is too slow) |
| `rst` | Radio watchdog resets, usually caused by supply problems |

---

## Troubleshooting

| Observation | Action |
|---|---|
| `nRF24 not found` and a blinking LED | Check the wiring and the 3.3 V supply, fit the 10-100 uF capacitor, and confirm the pin names against the labels on the module |
| `NOT PAIRED` and rapid blinking | Pair the units as described above |
| esptool reports that it cannot connect | Hold the BOOT button while "Connecting..." is displayed. Check the cable, which must carry data |
| Build error: `'C:\Users\FIRSTNAME' is not recognized` | The Windows user folder name contains a space and a step in the board package fails on it. Install a different esp32 board package version (3.x) or build from an account without a space in its name |
| Encrypted link does not start after re-flashing one unit | Both units must hold the same key. After a full flash erase, set a new key on both |

---


## Repository layout

| Path | Purpose |
|---|---|
| `README.md` | This document |
| `LICENSE` | GNU General Public License v3.0 |
| `SECURITY.md` | Threat model, pairing rules, hardening checklist |
| `relay.ino` | Main sketch: tasks, radio, buttons, serial interface, housekeeping |
| `relay_config.h` | Pin assignments and all adjustable settings |
| `relay_secure.h` | Key derivation, packet sealing and opening, replay protection |
| `relay_crypto.h` | Selection between mbedtls and the built-in implementation |
| `relay_crypto_soft.h` | Built-in AES-128-CTR and HMAC-SHA256 |
| `relay_adpcm.h` | IMA ADPCM codec with transmittable state |
| `relay_proto.h` | Framing, loss recovery, jitter buffer |
| `relay_dsp.h` | DC blocker, high-pass filter, tone generator |
| `relay_power.h` | Battery level classification |
| `relay_cli.h` | Serial command parser |
| `spsc_ring.h` | Lock-free buffer between the two processor cores |

Core 0 runs a hardware-timer-driven audio task that handles only the ADC and DAC and never has access to key material. Core 1 runs all other functions. The two exchange data only through lock-free ring buffers.

---

## Planned work

- Hardware bring-up and field range measurements
- Variant with an I2S microphone and MAX98357A amplifier
- Transmit-side feedback so that the sender receives delivery information
- Frequency hopping for improved jamming resistance
- Enclosure design

---

## License

This project is licensed under the GNU General Public License v3.0; see [LICENSE](LICENSE). Release binaries are built from the tagged source of the same release.

---

## Acknowledgements

This project uses [RF24](https://github.com/nRF24/RF24) by TMRh20, [arduino-esp32](https://github.com/espressif/arduino-esp32) and [Mbed TLS](https://github.com/Mbed-TLS/mbedtls).

Maintained by [shadowcr3](https://github.com/shadowcr3).
