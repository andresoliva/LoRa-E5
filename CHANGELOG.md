# Changelog

All notable changes to this library are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and the project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html):
bug fixes bump the patch number, backward-compatible API changes the minor number.

## [Unreleased]

### Fixed
- `setFrequencyBand()` sent the wrong band name for 10 of the 14 bands
  (for example AU915 sent "AS923") and read past the end of its name table
  for `UNDEF`. The table now matches `_physical_type_t`, with a compile-time
  check. (#11, first reported in #1)
- Invalid header guard name, which produced two preprocessor warnings in every
  build that included `LoRa-E5.h`. (#38)
- `readBuffer()` used an uninitialised index, cleared 512 bytes of the caller's
  buffer regardless of its size, and did not terminate the string. (#9)
- A module response longer than 511 bytes (for example UART noise) overflowed
  the internal receive buffer and corrupted neighbouring fields. Reception now
  stops when the buffer is full. (#10)
- `getbitRate()` reported success with a stale bitrate when the module did not
  answer or answered with an error, and crashed on a truncated answer. It now
  returns 0 and leaves the caller's values unchanged. (#12)
- `getbitRate()` reported SF12's bitrate for every data rate, because all six
  spreading-factor branches assigned SF12. (#15)
- The band-name table kept its pointer array in RAM; it now lives in flash only
  (56 bytes less RAM on 32-bit boards such as the ESP32). (#49)
- Command timing stored `millis()` in an `int`: every command timed out once
  uptime passed 24.8 days on platforms with a 64-bit `unsigned long`, and after
  32.7 s on MCUs with a 16-bit `int`. (#17)  
- `getChannel()` always reported failure: it sent the query twice and checked
  the second answer for "+ADR: ON". It now sends it once and checks for "+CH:". (#16)
- The text versions of `transferPacket()`, `transferPacketWithConfirmed()` and
  `transferProprietaryPacket()` wrote past the command buffer for messages
  longer than about 540 characters. Such messages are now rejected (return 0)
  without sending anything. (#13)
- Functions that send several commands (`setId()`, `setKey()`,
  `transferPacketWithConfirmed()`, `initP2PMode()` and others) returned only the
  last command's time, because of `=+` typos instead of `+=`. They now return
  the total. (#14)
- `setSpreadFactor()` compared the spreading factor with `NULL` to select
  EU868 DR7 (FSK); it now compares with `SFX`. No change in behaviour; removes
  a compiler warning. (#18)
- `receivePacketP2PMode()` cleared its receive buffer with a `strncpy` and a
  `strlcpy` that did not do what their comments said; it now writes a single
  terminator. No change in behaviour. (#19)
- `getReceiveWindowFirst()` sent `AT+RXWIN1TRY=<number>` built from the address
  of the C library function `time()`, so the module received a random value.
  It now sends the query form `AT+RXWIN1TRY`. (#20)
- `setConfirmedMessageRetryTime()` waited for "+RETRY=n" but the module answers
  "+RETRY: n", so it always reported failure. (#21)
- `setOTAAJoin(FORCE)` sent a plain `AT+JOIN`, so an already-joined device never
  re-joined. It now sends `AT+JOIN=FORCE`. (#22)
- `transferPacketP2PMode(char*)` sent `AT+TXLRSTR` without the `TEST=` prefix,
  so P2P text was never transmitted, and it wrote past the command buffer for
  long texts. It now sends `AT+TEST=TXLRSTR,"<text>"` and rejects texts that
  do not fit (return 0). (#23)
- `getTransmissionPower()` used an uninitialised value for bands below 800 MHz
  and for power levels it has no measurement for, so it returned garbage. It
  now returns -1.0 in those cases. (#24)
- `setClassType()` with a value other than `CLASS_A` or `CLASS_C` sent
  `AT+CLASS=` with an uninitialised letter. It now returns 0 without sending
  anything. (#25)
- The constructor left `bitRate`, `txHead_time`, `SF_last`, `BW_last`,
  `FREQBAND_last`, `baud_rate_set` and the command buffers uninitialised, so
  `readbitRate()` returned garbage before `init()`. All members now start
  with defined values. (#26)
- `setSpreadFactor()` did not count the time of the frequency band command it
  sends when no band was set yet. (#59)
- `receivePacketP2PMode()` emptied the UART before parsing, so it discarded
  the packet it was meant to read and always returned 0, and it ignored its
  `timeout`. It now waits up to `timeout` ms for a packet, and never reads
  past the received payload when `LEN` is larger. (#61)
- The `basic_debug` example did not compile ("#endif without #if"): an
  `#ifdef` shared a line with `{`. (#34)
### Added
- Host test harness: the library builds on a PC against an Arduino stub and an
  in-process Wio-E5 simulator, with Unity tests (`make test`). (#7)
- Python Wio-E5 simulator for running the examples on a real board without the
  radio module (`tools/wioe5_sim`). (#7)
- Continuous integration: host tests with sanitizers, simulator self-test,
  cppcheck, example builds for XIAO ESP32S3 and Nano 33 BLE, arduino-lint. (#8)

## [1.1.3] - 2023-09-04

### Changed
- Low-power auto mode now turns the UART off and on around each command,
  saving about 300 µA.

### Added
- Tested support for the XIAO ESP32S3.

## [1.1.1] - 2023-08-29

### Added
- Support for the XIAO ESP32S3.
- Spreading-factor sweep example.

### Fixed
- Setting the device class.

## [1.1.0] - 2023-08-04

First stable release.

[Unreleased]: https://github.com/andresoliva/LoRa-E5/compare/V1.1.3...develop
[1.1.3]: https://github.com/andresoliva/LoRa-E5/compare/V1.1.1...V1.1.3
[1.1.1]: https://github.com/andresoliva/LoRa-E5/compare/v1.1.0...V1.1.1
[1.1.0]: https://github.com/andresoliva/LoRa-E5/releases/tag/v1.1.0
