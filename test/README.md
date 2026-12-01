# Host tests

The library is built on the PC against a small Arduino stub and an in-process
Wio-E5 simulator, then tested with [Unity](https://github.com/ThrowTheSwitch/Unity).
No board and no module needed.

```
make test            # every test/test_*.cpp
make test SAN=1      # + AddressSanitizer, UBSan, bounds-strict (Linux/WSL/CI)
make lint            # cppcheck + the '=+' rule
```

Unity is expected next to the repository (`../Unity`); pass `UNITY_DIR=...` otherwise.
On Windows run these from the **MSYS2 UCRT64** shell. MinGW has no AddressSanitizer,
so `SAN=1` only works in WSL and in CI.

## How it fits together

| Piece | File | Role |
| --- | --- | --- |
| Arduino stub | `stubs/Arduino.h/.cpp` | `millis()`/`delay()` on a virtual clock, `Serial`/`SerialUSB` captured, `UART`/`Serial1` wired to the simulator |
| Simulator | `sim/WioE5Sim.h/.cpp` | Parses AT commands, keeps the module state, schedules responses on the virtual clock |
| Tests | `test_*.cpp` | One file per area. `test_smoke.cpp` proves the harness works and must always pass |

Time only moves when the library calls `delay()`, so a test of a 5-second join runs in microseconds
and is fully repeatable.

## Writing a bug test (step 3 of the fix workflow)

```cpp
void test_au915_sends_its_own_band_name(void) {   // B03
    dev->init();
    dev->setFrequencyBand(AU915);
    TEST_ASSERT_EQUAL_STRING("AU915", wioe5().band().c_str());
}
```

It must fail on `main` and pass with your fix. Copy `setUp()`/`tearDown()` from `test_smoke.cpp`.

### Useful simulator calls

| Call | Use it to |
| --- | --- |
| `wioe5().commands()`, `last_command()` | check exactly what the library sent |
| `band()`, `data_rate()`, `power()`, `port()`, `mode()`, `joined()`, `uplinks()` | check the module state the library produced |
| `override_next("AT+POWER", raw)` | answer the next matching command with any bytes, e.g. 700 bytes of junk before the ACK (B02) |
| `set_extra_response_bytes(n)` | pad every response |
| `inject_bytes("noise", ms)` | UART noise at a given time |
| `set_silent(true)` | module missing (B12) |
| `set_module_baud(115200)` | baud auto-detection |
| `set_join_result(false)`, `set_ack_lost(true)` | network failures |
| `set_rx_buffer_size(n)`, `rx_overflow_bytes()` | the board's RX buffer filling during a long `delay()` |
| `set_strict_syntax(true)` | a module that rejects `AT+X= arg` (B13) |
| `inject_p2p_packet("AABB")` | a P2P packet while in `RXLRPKT` |

### Things the sanitizers catch, and one they don't

`recv_buf` and `cmd` sit next to each other inside `LoRaE5Class`. An overflow from one into the other
stays inside the object, so AddressSanitizer cannot see it. `-fsanitize=bounds-strict` (on with
`SAN=1`) catches it as `index 512 out of bounds for type 'char [512]'`.

## Limits of the model

Responses follow the LoRa-E5 AT Command Specification v1.0. Lines marked `VERIFY` in
`sim/WioE5Sim.cpp` are best guesses at exact wording (error codes, P2P "TX DONE",
key echo case). Check them on a real module in the "Hardware validation" milestone and update
both simulators (`sim/WioE5Sim.cpp` and `tools/wioe5_sim/wioe5_sim.py`).
