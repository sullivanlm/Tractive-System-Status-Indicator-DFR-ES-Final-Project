# TSSI Board 2 firmware

The ESP32-C3 project implements the CAN heartbeat and a task watchdog. The
PC demo exercises the frame encoding and simulates timestamped BMS and IMD
changes. GPIO interrupts for the real fault signals and physical board
testing are pending. The indicator lights and fault latch are hardware
functions.

## Run the PC demo

From this directory with a C compiler on PATH:

```sh
gcc -std=c11 -Wall -Wextra -Werror tssi.c demo.c -o tssi-demo
```

Run `./tssi-demo` on Linux or macOS, or `.\tssi-demo.exe` in PowerShell.
At 2400 ms the BMS reports a fault. At 3500 ms the IMD reports one too.
At 4200 ms both recover. Heartbeats come once per simulated second, and
the counter goes from 0 through 8 before starting over.
The demo advances a virtual clock, so ten simulated seconds finish immediately.

## Draft CAN 2.0A messages

Both are standard 11-bit frames with 8 data bytes. IDs are proposed for the
demo and need team agreement before use on a shared bus.

| ID | Purpose | Byte 0 | Byte 1 | Byte 2 | Byte 3 | Bytes 4–7 |
| --- | --- | --- | --- | --- | --- | --- |
| 0x500 | Fault change | Current faults | Changed inputs | Reserved (0) | Reserved (0) | Time the change was observed |
| 0x501 | Heartbeat | Current faults | Diagnostic error flags | Counter 0–8 | Reserved (0) | Uptime when prepared |

In the fault and changed-input fields, bit 0 is BMS and bit 1 is IMD.
A set fault bit means the fault is active. A changed-input bit can indicate
either a new fault or recovery. The timestamp fields are unsigned 32-bit
milliseconds since boot, stored least significant byte first. The demo
passes zero for diagnostic errors. A fault present at startup appears in
the first heartbeat because the initial sample establishes the baseline.
The counter increments for each heartbeat prepared, so a dropped frame
can appear as a gap at the receiver.

## ESP32-C3 bench heartbeat

The `esp32/` project uses ESP-IDF and the Board 2 layout's CAN pins, GPIO 1
for TX and GPIO 3 for RX. With PlatformIO installed, build from this directory:

```sh
pio run -d esp32
```

The bench profile targets the ESP32-C3 with 4 MB of flash. PlatformIO puts
the application image at `esp32/.pio/build/esp32-c3/firmware.bin` alongside
the bootloader and partition table.

If Windows reports that the link command is too long, shorten the project
and PlatformIO core paths. A temporary drive letter for the workspace
works when both are under the same directory.

Use `pio run -d esp32 -t menuconfig` and open **TSSI bench CAN** to change
the bitrate and heartbeat ID. The bench defaults are 500 kbit/s and
`0x501`. Confirm the final settings with the team before joining a shared
bus. With ESP-IDF 5.4 installed, you can also run `idf.py set-target esp32c3`
and `idf.py build` from `esp32/`.

Keep ESP-IDF's task watchdog startup and reboot-on-panic settings enabled.
The firmware enrolls its main task and services the watchdog after each loop
iteration. If the task hangs for five seconds, the watchdog triggers a panic
and the configured panic handler reboots the chip.

The bench image sends the standard eight-byte heartbeat about once a second
in normal CAN mode. Byte 1 bit 7 is always set to indicate that BMS and IMD
inputs are unavailable. Treat byte 0 as unknown while that flag is set.
Byte 1 bit 0 reports a transmit failure since the most recent successful
transmission. Following CAN bus-off, the driver waits for recovery before
resuming heartbeat transmission. The bench image sends heartbeat frames
only. The fault-change ID in the table is the draft allocation for input
integration.

The PlatformIO ESP32-C3 build passed with ESP-IDF 5.4. The PC demo
produced three fault changes and wrapped the heartbeat counter from 8 to 0.
CAN transmission, physical fault inputs, and watchdog recovery still need
hardware checks.

After the Board 2 power, enable, and flashing setup are confirmed, check
the heartbeat on an isolated, low-voltage CAN bench with a second node
that can acknowledge frames. Verify the configured ID, eight-byte payload,
roughly one-second interval, and counter wrap from 8 to 0. BMS and IMD GPIO
integration requires the final pins and their conditioned logic polarity at
the ESP32. The raw 12 V inputs specified in the brief are active-low. Once
the GPIO mapping is confirmed, use a short interrupt handler to queue each
edge's time and input state for the main task to encode and transmit.
Verify watchdog recovery on the bench by deliberately stalling the main
task in a test build and checking that the board restarts.
