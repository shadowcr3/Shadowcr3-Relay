# Security Policy

This document describes the security model of Shadowcr3 Relay, the limits of that model, the rules for handling keys, and how to report a vulnerability.

## Scope

The system protects the voice link between **one pair** of units, designated role `a` and role `b`, that share a 128-bit pairing key. It is not designed for groups of more than two units.

## Protections

| Threat | Countermeasure | Verification |
|---|---|---|
| Eavesdropping | AES-128-CTR with a unique (epoch, counter) nonce per packet and a separate key for each direction | Host-tested |
| Forged or injected packets | HMAC-SHA256 tag truncated to 32 bits, encrypt-then-MAC, constant-time comparison | Host-tested: every single-bit modification, random packets, wrong key |
| Replay of captured packets | Strictly increasing 24-bit counter, persisted epoch, rejection of older epochs | Host-tested (see limitations) |
| Reflection of a unit's own packets | The two directions use independent keys | Host-tested |
| Nonce reuse after reboot or power loss | The transmit epoch is written to flash before the first packet of each boot. If the write fails, transmission stays disabled | Logic host-tested; flash handling not yet tested on hardware |
| Nonce reuse after counter exhaustion | The transmitter refuses to send at 2^24 packets in an epoch (about 11 hours of speech) instead of wrapping | Host-tested |
| Locating the link from public source code | The RF pipe address is derived from the key, so each pair uses its own address. This is a convenience, not a secrecy measure | Host-tested |
| Operation without a key | Fail closed: the radio is powered down and transmission is refused | Code review |
| Active probing of the link | `bad=` and `replay=` counters, and an audible and serial alarm at 50 or more invalid packets per second | Logic host-tested |
| Key disclosure through the repository | No key exists in the source code or in release binaries. The key is entered over the serial port | Code review |

## Cryptographic design

The pairing key is expanded with HKDF-SHA256 (salt `Shadowcr3-Relay-v1`, one expand block per label) into the following values.

| Label | Use |
|---|---|
| `enc A->B`, `mac A->B` | Encryption and authentication keys for packets sent by role `a` |
| `enc B->A`, `mac B->A` | Encryption and authentication keys for packets sent by role `b` |
| `rf address` | 5-byte nRF24L01+ pipe address |
| `fingerprint` | 4-byte value used to confirm that both units hold the same key |

Each packet carries a 2-byte epoch and a 3-byte counter in clear text, 23 bytes of AES-128-CTR ciphertext, and a 4-byte tag computed over the first 28 bytes. A receiver performs the inexpensive epoch and counter checks first, then the tag check, and changes its replay state only after a packet has authenticated.

Only AES-128-CTR and HMAC-SHA256 are used. They are taken from mbedtls when the ESP32 board package provides it. Otherwise a built-in implementation (`relay_crypto_soft.h`) is used automatically. That implementation was compared with mbedtls on 6,000 randomised inputs and checked against the RFC 4231, NIST SP 800-38A and FIPS-197 test vectors. The firmware contains no other cryptography. The built-in AES is table-based and not constant-time, which concerns only an attacker with local access to the chip and not one who is receiving the radio signal. Key derivation and the packet format were cross-checked against an independent implementation in Python.

## Limitations

| Limitation | Consequence |
|---|---|
| Jamming | Any 2.4 GHz transmitter can disrupt the link. The alarm reports abnormal activity but cannot prevent it |
| Traffic analysis | Content is hidden, but the timing and duration of speech and the approximate position of the transmitter remain observable |
| 32-bit authentication tag | About 2^31 attempts are needed on average to produce one forgery, which the alarm would report long before. A forgery injects only about 5 ms of noise, because the attacker cannot choose the plaintext. The short tag is a consequence of the 32-byte payload limit |
| Delayed replay of packets the receiver never received | A packet that was lost and later captured can be delivered while its counter is still ahead of the receiver's. The effect is a few milliseconds of stale audio |
| Replay window after a receiver restart | The highest counter is held only in memory. Until the next genuine packet arrives, captured packets from the current epoch are accepted. Packets from earlier epochs remain blocked |
| No forward secrecy | Anyone who obtains the pairing key can decrypt previously recorded traffic and can impersonate either unit |
| Physical access | With flash encryption disabled, the key can be read from the chip over USB. See the hardening checklist |
| Serial exposure | `key gen` prints the pairing line on the serial port. Treat that terminal as secret. Generating the key on a trusted PC with `openssl rand -hex 16` and using `key set` is preferred |
| No independent audit | The protocol is a straightforward composition of standard components and is extensively tested, but it has not been reviewed by an independent party. It should not be relied upon where a breach could cause harm |

## Pairing and key management

1. Open a serial monitor at 115200 baud with the line ending set to Newline. An unpaired unit reports `NOT PAIRED`, its LED blinks rapidly and its radio is off.
2. Generate a key on a trusted computer: `openssl rand -hex 16`
3. Enter `key set <32 hexadecimal characters> a` on one unit and `key set <the same characters> b` on the other.
4. Run `status` on both units. The `fp=` values must be identical. The fingerprint is derived from the key and does not reveal it.
5. Clear the terminal history.

Rules:

- One unit is role `a` and the other role `b`, both with the same key.
- Nonce counters are stored in flash and tied to the fingerprint of the key. Entering a key that this unit has used before, including after `key clear`, continues its counters. A new key starts them from zero.
- **Erasing the flash destroys the counters.** This includes `esptool erase_flash`, the IDE option "Erase All Flash", and flashing `relay.merged.bin`, which overwrites the settings area. After any of these operations, **generate and enter a new key**. Entering the old key again would repeat nonces that have already been used on air.
- Flashing the application-only file `relay.app.bin` preserves the key and the counters.
- A unit that ran a pre-release test build should also be given a new key.
- After 65,534 boots of one transmitter the epoch space is exhausted and the pair must be re-keyed.
- If a unit is lost, treat the key as compromised and re-key the remaining unit.

## Pre-built binaries and supply chain

Release binaries contain no secrets. The key is entered over the serial port after flashing, so the same binary serves every user. Each release publishes a SHA-256 checksum for every file, and the checksum should be verified before flashing.

A checksum shows that a file matches what was published. It does not show that the machine that built it was uncompromised. Builds are not guaranteed to be bit-for-bit reproducible. Where the threat model includes a malicious binary, build the firmware from the tagged source with the board package version named in the release notes.

## Hardening checklist (physical access)

The following steps change eFuses permanently. Practise them on a spare board and consult the Espressif documentation for the exact chip revision before applying them to a unit in use.

1. **Flash encryption.** Protects the key at rest. The `status` command reports `flashEnc=on` or `OFF`, and the firmware warns at start-up while it is off. Release mode cannot be reverted.
2. **Secure boot.** Prevents modified firmware, for example firmware that sends out the key, from being installed. ESP32 revision 3 and later support Secure Boot V2.
3. **JTAG and UART download.** Disable JTAG, and in release mode disable the UART download mode, because debug and bootloader access bypass the measures above.
4. Keep one unfused board for development. A fully fused board cannot be reprogrammed freely.

## Verification

```bash
sudo apt install libmbedtls-dev
g++ -std=c++17 -O2 -pthread test/host_test.cpp -o /tmp/host_test -lmbedcrypto && /tmp/host_test
```

The suite covers the cryptographic test vectors, key derivation, rejection of every single-bit modification, wrong keys, reflection, nonce uniqueness over 20,000 packets, counter exhaustion, epoch rules, loss recovery through the encrypted path, an attacker injecting 886 forged, modified and replayed packets while the genuine audio remains bit-exact, and the serial command parser. Adding `-DRELAY_CRYPTO_PORTABLE` and removing `-lmbedcrypto` runs the same suite on the built-in cryptography.

## Reporting a vulnerability

Please report security issues privately. Use the "Report a vulnerability" option on the repository's Security tab if it is available. Otherwise open an issue that states only that a security problem exists, without technical details, and a private channel will be arranged. Include the firmware version, the board package version and the steps to reproduce.