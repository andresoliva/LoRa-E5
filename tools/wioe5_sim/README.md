# Wio-E5 simulator for real boards

`wioe5_sim.py` pretends to be a Wio-E5 module on a serial port. Run the library's
examples on a real board, with real UART timing, before you have the radio module.

```
pip install pyserial
python wioe5_sim.py --list            # find the port
python wioe5_sim.py --port COM7       # module at its default 9600 baud
python wioe5_sim.py --selftest        # no hardware
```

## Wiring

| Board | Library uses | Connect the simulator to |
| --- | --- | --- |
| ESP32, XIAO ESP32S3 | `HardwareSerial(0)`: UART0, the USB port | The board's own USB COM port. No wiring. Close the IDE's Serial Monitor first |
| Nano 33 BLE / Sense, XIAO nRF52840 | `Serial1` (D0/D1 or the pins passed to `init(tx, rx)`) | A 3.3 V USB-UART adapter: adapter RX to board TX, adapter TX to board RX, GND to GND |

On ESP32 the sketch's own `Serial.print` text shares the line with the AT traffic. The simulator
logs it as `board` and does not answer it.

## What you see

```
    0.998  <<    AT+
    1.003  >>    +AT: OK
    1.299  board Hello from the sketch
    1.900  <<    AT+CMSG="hi"
    1.900  sim   uplink CMSG 'hi' (2 bytes, DR0)
    2.733  >>    +CMSG: Wait ACK
    3.783  >>    +CMSG: ACK Received
    3.833  >>    +CMSG: Done
```

`<<` is what the board sent, `>>` what the simulated module answered. Airtime follows the data
rate (SF12 at DR0 is slow on purpose).

## Fault injection

| Option | Simulates | Exercises |
| --- | --- | --- |
| `--baud 115200` | module already set to another speed | baud auto-detection in `init()` |
| `--silent` | module missing or unpowered | B12 (`init()` hangs) |
| `--extra-bytes 700` | oversized or noisy responses | B02 (receive buffer overflow) |
| `--join-fail` | no gateway in range | join error handling |
| `--ack-lost` | gateway never acknowledges | confirmed-uplink error handling |
| `--strict` | a module that rejects `AT+X= arg` | B13 |
| `--p2p-every 5` | a P2P packet every 5 s in `RXLRPKT` mode | P2P receive |

## Limits

Same model as the host-test simulator (`test/sim/WioE5Sim.cpp`); keep the two in step.
It does not model radio range, duty-cycle limits or downlink payloads beyond the ACK.
Lines marked `VERIFY` in the source should be checked against a real module.
