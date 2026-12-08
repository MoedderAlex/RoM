<!-- Made with Claude (Claude Code, Anthropic) -->
# AZ3166 hardware node: sensor telemetry over MQTT

This section covers the working hardware node built on the **MXChip AZ3166 IoT DevKit**, running **Eclipse ThreadX / NetX Duo**. The board reads its onboard sensors, shows them on its OLED screen, and publishes them to an MQTT broker so any laptop on the hackathon network can pull live readings without touching the hardware.

Code lives under [`MXChip/AZ3166`](../MXChip/AZ3166) and is based on [eclipse-threadx/samplex](https://github.com/eclipse-threadx/samplex). See [`MXChip/AZ3166/README.md`](../MXChip/AZ3166/README.md) for the original toolchain/cloning instructions (ARM GCC, CMake, Ninja, submodules).

## What's in `MXChip/AZ3166`

- **`starter` app** — connects to Wi-Fi, reads the four onboard sensors (temperature/humidity, pressure, accelerometer, magnetometer) every 2 seconds, prints them over the serial console (115200 baud) and renders them in a small 6x8 font on the OLED screen.
- **`mqtt` app** — same sensors, but it follows the RoM sensor contract (`libs/rom-common/rom_common/contracts.py`): every 500 ms it publishes a JSON message with the temperature on `rom/sensor/battery/temp` (QoS 0), and it keeps `rom/sensor/battery/status` (`online` / `offline`, QoS 1, retained; `offline` is the MQTT Last Will) up to date. Publishing anything to the board's `ThreadXAZ3166/incoming` topic still triggers an immediate extra message. This is the one running for the hackathon demo.
  - **Guardian state on the OLED:** it subscribes to `rom/actuator/display/cmd` (QoS 1, retained; published by `services/guardian`) and shows state, `temp_c` and reason on the lower three lines. Invalid commands are ignored, and with no command for 5 seconds it shows `G:NO LINK`.
  - **Reconnects by itself:** if the broker goes away the board keeps retrying (1, 2, 4, 8, then every 10 s), and on reconnect it restores the Last Will, publishes `online` again and re-subscribes, so telemetry and the display resume without a reset.
  - **Fault injection with the buttons:** hold A, B or A+B to make the board itself misbehave, see [below](#fault-injection-with-the-buttons).
  - **Hardened I2C access:** bounded I2C timeouts, sensors that keep the last good value, automatic bus recovery, see [below](#firmware-hardening-i2c).
- Two small fixes worth knowing about if you touch this code:
  - `ssd1306_conf.h`: enabled the `Font_6x8` tiny font (it ships disabled) so four sensor lines fit on the 128x64 OLED at once.
  - Standard `printf`/`snprintf` on this target are built without float support (newlib-nano). Any `%f` formatting must go through nanoprintf's own `npf_snprintf` (`#include "nanoprintf.h"`) instead — see `app/starter/main.c` and `app/mqtt/telemetry.c`.

## Building and flashing

```bash
cd MXChip/AZ3166
git submodule update --init   # fetches threadx + netxduo if you haven't already
bash scripts/build.sh starter   # or: bash scripts/build.sh mqtt
```

Wi-Fi credentials are never committed. For the `mqtt` app, create a git-ignored `MXChip/AZ3166/app/mqtt/cloud_config_local.h` next to `cloud_config.h` with your own values:

```c
#define WIFI_SSID     "your-ssid"
#define WIFI_PASSWORD "your-password"
```

Set the IP of your broker in the same file (use your laptop's LAN IP); it overrides the default in `cloud_config.h`:

```c
#define MQTT_LOCAL_BROKER_IP (IP_ADDRESS(192, 168, 1, 50))
``` For the `starter` app, fill in `app/starter/cloud_config.h` locally and do not commit it.

The ThreadX / NetX Duo submodules are pinned to known-working revisions (newer 6.5.x-era revisions fail DHCP with this WICED stack). Do not update them.

The WICED SDK (prebuilt Wi-Fi driver) is not in this repository: the first CMake configure downloads it from
[eclipse-threadx/getting-started](https://github.com/eclipse-threadx/getting-started) at a pinned commit and checks each
file against its SHA-256 (`MXChip/AZ3166/lib/CMakeLists.txt`). The first build therefore needs internet access.

Flashing is drag-and-drop: the board mounts as a USB mass storage drive. Copy the built binary onto it:

```bash
cp build/app/mxchip_threadx.bin /media/<you>/AZ3166/
```

The board resets and runs the new firmware automatically. Note: after a flash, the drive sometimes remounts read-only (the host sees the mid-flash USB disconnect as an I/O error). Remount it before copying again:

```bash
udisksctl unmount -b /dev/sda && udisksctl mount -b /dev/sda
```

Serial console (boot log, sensor prints): `/dev/ttyACM0` (or the equivalent serial port on your OS) at 115200 baud, e.g. `screen /dev/ttyACM0 115200`.

## Fault injection with the buttons

The `mqtt` app turns the two user buttons into a physical fault generator: the board itself starts to send what a failing
sensor or a failing device would send, so the guardian, the DFM, OpenSOVD and the evidence collector can be tested with real
hardware in the loop. A fault lasts **as long as the button is held**; releasing it ends the fault at once.

| Hold | Mode | What the board does | What the guardian should do (board = cell 1, default thresholds) |
|---|---|---|---|
| **A** | `STUCK` | publishes the reading frozen at the moment A was pressed, and `seq` stops counting | `cell1.signal_stuck` after `STUCK_S` (10 s); the other cells keep the pack monitored. The adapter logs `seq_duplicate` |
| **B** | `DROPOUT` | publishes nothing, but stays connected to the broker (no Last Will) | `chip_silent` after `CHIP_TIMEOUT_MS` (1.5 s), state `SENSOR_FAULT` "chip silent" |
| **A+B** | `OUT OF RANGE` | publishes a ramp that starts at the real reading and rises 20 °C per second (10 °C per 500 ms message) up to 160 °C | `cell1.rate_implausible` at once, `cell1.out_of_range` above 150 °C; the hot reading is kept while it is plausible, so the pack may go `CRITICAL` and `MITIGATING` on the way |

While a fault is active the **RGB LED is red**, the OLED shows `FAULT:<mode>` on the pressure line, and the serial console
prints `Fault mode: STUCK` (and `Fault mode: NONE` on release). The payload and topics do not change (`device_id`, `seq`,
`ts_ms`, `temp_c`), so the adapter and everything behind it treat the faulty board like any other cell 1. `seq` never goes
backwards, because the adapter reads a drop as a reboot. During `DROPOUT` even a message on the on-demand topic does not
publish.

The code is in [`MXChip/AZ3166/app/mqtt/fault_inject.c`](../MXChip/AZ3166/app/mqtt/fault_inject.c): a small thread polls the
buttons every 100 ms and the telemetry thread applies the requested mode once per cycle. The demo handlers for the buttons in
`app/common/board_init.c` are overridden with empty ones, otherwise they would fight over the RGB LED. The ramp speed and cap
can be changed at build time with `FAULT_RAMP_C_PER_S` and `FAULT_RAMP_MAX_C`.

### Judged hardware campaigns

The same three faults run as normal, judged campaigns, with you as the fault injector: the fault runner counts down, asks you
to hold the button, logs `fault_injected` at that moment and asks you to release it. The evidence collector then judges
the run (PASS / FAIL / INCONCLUSIVE), traces it to the safety case (SR-12 to SR-14) and writes the same record and bundle entry
as for a simulated fault.

```bash
make hw                                        # the board is cell 1, the simulator fills cells 2-4
make campaigns-hardware                        # board_stuck, board_dropout, board_ramp
make campaign C=hardware/board_stuck           # follow the prompts on the terminal, hold the button the runner asks for
```

Details (prompts, timing, rules): [fault-injector README](../services/fault-injector/README.md#hardware-campaigns-judged-runs-with-the-physical-board).
For a free-form test (press whatever you like, nothing is judged) use the observe campaign
`make campaign C=manual/board_observe`; it ends as `OBSERVED`. Every record also holds the OpenSOVD fault list from before
and after the run (`diagnostics_before` / `diagnostics_after`, [evidence collector](../services/evidence-collector/README.md#evidence-record)),
so a DTC that was already there is not mistaken for one raised by the run.

## Firmware hardening (I2C)

The OLED and the sensors share one I2C bus, and a stuck transfer used to freeze the thread that made it. The `mqtt` app and the
board support package now handle that:

| Change | Where |
|---|---|
| OLED transfers time out after 100 ms instead of waiting forever (`HAL_MAX_DELAY`) | `lib/mxchip_bsp/ssd1306/ssd1306.c` |
| The HTS221 and LPS22HB readiness check used a `static` timeout that ran out after a few calls and then checked nothing; it is local now | `lib/mxchip_bsp/stm_sensor/Src/hts221_read_data_polling.c`, `lps22hb_read_data_polling.c` |
| A failed raw read returns the last good value instead of a value computed from a zeroed buffer, which looked like a real, constant reading. For that, the sensors' register read now reports the I2C error | the same two files |
| If the I2C peripheral is not ready, it is re-initialised; if that does not help, the bus is recovered by clocking SCL up to 9 times as plain GPIO (PB8/PB9) and sending a STOP, which releases a slave that holds SDA low | `app/mqtt/i2c_recover.c`, called at the start of every telemetry cycle |

There is no I2C mutex: in the `mqtt` app only the telemetry thread uses the bus (the OLED and all sensors); the button thread
only reads GPIO and `display_cmd.c` only stores the received command. Add a mutex if you add a second I2C user.

## Credits

The button fault injection, the I2C hardening of the firmware and the hardware campaigns were added by the **FEVengers team**,
who worked on the same hackathon challenge independently: their repository is separate from this one, and these are features
they came up with, built here against RoM's contracts (topics, payload, DTC names, safety case).
