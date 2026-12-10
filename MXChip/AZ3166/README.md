<!--
  Copyright (c) 2024 Eclipse Foundation
 
  This program and the accompanying materials are made available 
  under the terms of the MIT license which is available at
  https://opensource.org/license/mit.
 
  SPDX-License-Identifier: MIT
 
  Contributors: 
      Frédéric Desbiens - Initial version.

      Andy Riexinger - Documentation for Mac M1.

-->

# Eclipse ThreadX IoT DevKit Starter Application

This starter application is an adaptation of a sample developed originally by Microsoft. The original code can be found here:

[https://github.com/eclipse-threadx/getting-started](https://github.com/eclipse-threadx/getting-started)

We removed code providing support for Azure IoT Cloud. The only board supported is the MXChip AZ3166 for the time being.

## Cloning this repository
Eclipse ThreadX and Eclipse ThreadX NetX Duo are included as submodules.

When cloning, you must specify the `--recurse-submodules` option to get the code for the submodules. If you forget this option, just run the following commands in the root folder of your clone. 

```
git submodule init
git submodule update --recursive
```

## Prerequisites

### Computer
Theoretically, any recent laptop running Windows 11, Linux, or MacOS should do.

We tested on the following environments:
- Windows 11 24H2 (Version 10.0.26100.2161)
- Ubuntu 22.04.5 LTS (Windows Subsystem for Linux version 2.3.24.0)
- Mac M1, macOS Sonoma 14.6.1 (23G93), native
- Mac M1, macOS Sonoma 14.6.1 (23G93), Parallels Desktop for Mac Version 17.1.7 (51588), Ubuntu 22.04.5 LTS


### IoT DevKit
This sample is preconfigured to work with the [MXChip AZ3166 board](https://docs.mxchip.com/en/nr6ggk/blyezpv6gkqicywi.html).

This board can run Eclipse ThreadX but is also Arduino compatible.

The board features a [STM32F412RG MCU](https://www.st.com/en/microcontrollers-microprocessors/stm32f412rg.html) from STMicroelectronics. The MCU is clocked at 100Mhz and comes with 1 Mbyte of flash memory and 256Kbytes of SRAM.

The AZ3166 has the following hardware onboard:
- 128*64 dot matrix OLED display: VGM128064
- RGB LED lights controlled by P9813
- Temperature and Humidity Sensor: HTS221
- Atmospheric pressure sensor: LPS22HB
- Bidirectional mono audio ADC/DAC: NAU88C10, microphone and 3.5mm headphone jack
- Six-axis accelerometer: LSM6DSL
- Geomagnetic sensor: LIS2MDL
- DC motor
- Two buttons
- Three LED indicators

The board also features WiFi connectivity. However, only 2.4GHz networks are supported.

This starter application is preconfigured to provide access to some, but not all, of the peripherals above.

### Developer tools
In terms of tooling, all you need to work on the challenge is CMake, Ninja, and a suitable C compiler. Naturally, having Git installed could help as well. ;-)

The source code for ThreadX and related modules is very portable and compliant with all "required" and "mandatory" rules of MISRA-C:2004 and MISRA C:2012. Most modern C compilers should be able to compile it. The official build pipelines rely on Arm's embedded GNU toolchain.

Below are instructions to install the tools.

**Ubuntu**
```
apt install ninja-build cmake 
```

Then, download and install Arm's embedded GNU toolchain, available at [https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)

The following will download and unpack version 13.3.rel1 of the software to `/opt`.
``` 
wget https://developer.arm.com/-/media/Files/downloads/gnu/13.3.rel1/binrel/arm-gnu-toolchain-13.3.rel1-x86_64-arm-none-eabi.tar.xz
sudo tar xJf arm-gnu-toolchain-13.3.rel1-x86_64-arm-none-eabi.tar.xz -C /opt
```

To test, you can run the following commands:
```
export PATH=$PATH:/opt/arm-gnu-toolchain-13.3.rel1-x86_64-arm-none-eabi/bin
arm-none-eabi-gcc --version
```

**MacOS**

For Mac M1, we tested using version 14.2.rel1. Below are links to download. The install is similar to Linux. 

- Mac M1 native: [arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi.pkg](https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-darwin-arm64-arm-none-eabi.pkg)
- Ubuntu 22.04.5 on Mac M1 via Parallels Desktop: [arm-gnu-toolchain-14.2.rel1-aarch64-arm-none-eabi.tar.xz](https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-aarch64-arm-none-eabi.tar.xz)


**Windows**
```
winget install --id=Arm.GnuArmEmbeddedToolchain  -e
winget install --id=Ninja-build.Ninja  -e
winget install --id=Kitware.CMake  -e
```

## Available Applications

The application supports multiple configurations that you can select at build time:

- **`starter`**: Connects to Wi-Fi, reads the four onboard sensors (temperature/humidity, pressure, accelerometer, magnetometer) every 2 seconds, prints them over the serial console (115200 baud) and renders them in a small 6x8 font on the OLED screen.
- **`mqtt`**: Same sensors, but follows the RoM sensor contract (`libs/rom-common/rom_common/contracts.py`): every 500 ms it publishes a JSON message with the temperature on `rom/sensor/battery/temp` (QoS 0), and it keeps `rom/sensor/battery/status` (`online` / `offline`, QoS 1, retained; `offline` is the MQTT Last Will) up to date. Publishing anything to the board's `ThreadXAZ3166/incoming` topic still triggers an immediate extra message.
  - **Guardian state on the OLED**: It subscribes to `rom/actuator/display/cmd` (QoS 1, retained; published by `services/guardian`) and shows state, `temp_c` and reason on the lower three lines. Invalid commands are ignored, and with no command for 5 seconds it shows `G:NO LINK`.
  - **Reconnects by itself**: If the broker goes away the board keeps retrying (1, 2, 4, 8, then every 10 s), and on reconnect it restores the Last Will, publishes `online` again and re-subscribes, so telemetry and the display resume without a reset.
  - **Fault injection with the buttons**: Hold A, B or A+B to make the board itself misbehave (see [Fault Injection](#fault-injection-with-the-buttons) below).
- **`telemetry`**: Adds code to read the on-board sensors and print the output.
- **`arcade`**: A collection of arcade games. Thanks to Sébastien Heurtematte for this contribution!

## Compiling and running the application
To compile the application, use the provided scripts in the `MXChip/AZ3166/scripts` folder.

### Windows (PowerShell)
You can build the application using `build.ps1`. It accepts a `-Config` parameter to select the application version (`starter`, `arcade`, `telemetry`, or `mqtt`).
```powershell
.\scripts\build.ps1 -Config starter
```

To deploy, use `deploy.ps1` (adjust the destination drive as needed):
```powershell
.\scripts\deploy.ps1 -Destination D:
```

### Linux / MacOS (Bash)
Use `build.sh` with the configuration name as the first argument.
```bash
./scripts/build.sh starter
```

To deploy, use `deploy.sh` (adjust the destination path as needed):
```bash
./scripts/deploy.sh /Volumes/AZ3166
```

To deploy your code on the AZ3166, just plug the board on your computer. When you do so, this will create a virtual drive and a serial port over USB.

Once compilation is finished, you will find the executable in the `MXChip/AZ3166/build/app` folder. The default filename is `mxchip_threadx.bin`. Just copy that file to the virtual drive and the AZ3166's boot loader will reset the board and execute your code.

The board resets and runs the new firmware automatically. Note: after a flash, the drive sometimes remounts read-only (the host sees the mid-flash USB disconnect as an I/O error). Remount it before copying again:

```bash
udisksctl unmount -b /dev/sda && udisksctl mount -b /dev/sda
```

You can use any terminal application to connect to the serial port and monitor your application's output. We recommend Tera Term (installable via `winget` on Windows) or [SerialTools](https://apps.apple.com/de/app/serialtools/id611021963?mt=12) on MacOS. Just make sure you set the baud rate to **115,200**.

The serial console displays the boot log and sensor readings. Access it at `/dev/ttyACM0` (or the equivalent serial port on your OS) at 115200 baud, e.g. `screen /dev/ttyACM0 115200`.

If you deployed this application without any changes, you will get the following output in your terminal:

> ```
> Scanning I2C bus
> ..........................0x1a...0x1e.0x20...........................0x3c...............................0x5c..0x5f..........0x6a.....................
>
> Starting Eclipse ThreadX thread
> 
>
> Initializing WiFi
> ERROR: wifi_ssid is empty
> ERROR: wifi_init (0x00000043)
> ERROR: Failed to initialize the network (0x00000043)
> ```

### WiFi configuration
To connect the board to a WiFi network, edit the following constants found in `cloud_config.h`:

- `HOSTNAME`
- `WIFI_SSID`
- `WIFI_PASSWORD`

Make sure to select an appropriate value for `WIFI_MODE` as well.

For the `mqtt` app, create a git-ignored `cloud_config_local.h` next to `cloud_config.h` with your own values:

```c
#define WIFI_SSID     "your-ssid"
#define WIFI_PASSWORD "your-password"
```

Set the IP of your broker in the same file (use your laptop's LAN IP); it overrides the default in `cloud_config.h`:

```c
#define MQTT_LOCAL_BROKER_IP (IP_ADDRESS(192, 168, 1, 50))
```

For the `starter` app, fill in `cloud_config.h` locally and do not commit it.

If the WiFi is properly configured, you will get the output below at application startup:

> ```
> Initializing WiFi
>       MAC address: C8:93:46:88:6F:9E
> SUCCESS: WiFi initialized
> ```

## Important Notes for Development

### Submodule Versions
The ThreadX / NetX Duo submodules are pinned to known-working revisions (newer 6.5.x-era revisions fail DHCP with this WICED stack). Do not update them.

### WICED SDK
The WICED SDK (prebuilt Wi-Fi driver) is not in this repository: the first CMake configure downloads it from [eclipse-threadx/getting-started](https://github.com/eclipse-threadx/getting-started) at a pinned commit and checks each file against its SHA-256 (`MXChip/AZ3166/lib/CMakeLists.txt`). The first build therefore needs internet access.

### Code Changes
Two small fixes worth knowing about if you touch the code:
  - `ssd1306_conf.h`: enabled the `Font_6x8` tiny font (it ships disabled) so four sensor lines fit on the 128x64 OLED at once.
  - Standard `printf`/`snprintf` on this target are built without float support (newlib-nano). Any `%f` formatting must go through nanoprintf's own `npf_snprintf` (`#include "nanoprintf.h"`) instead — see `app/starter/main.c` and `app/mqtt/telemetry.c`.

## Fault Injection with the Buttons

The `mqtt` app turns the two user buttons into a physical fault generator: the board itself starts to send what a failing sensor or a failing device would send, so the guardian, the DFM, OpenSOVD and the evidence collector can be tested with real hardware in the loop. A fault lasts **as long as the button is held**; releasing it ends the fault at once.

| Hold | Mode | What the board does | What the guardian should do (board = cell 1, default thresholds) |
|---|---|---|---|
| **A** | `STUCK` | publishes the reading frozen at the moment A was pressed, and `seq` stops counting | `cell1.signal_stuck` after `STUCK_S` (10 s); the other cells keep the pack monitored. The adapter logs `seq_duplicate` |
| **B** | `DROPOUT` | publishes nothing, but stays connected to the broker (no Last Will) | `chip_silent` after `CHIP_TIMEOUT_MS` (1.5 s), state `SENSOR_FAULT` "chip silent" |
| **A+B** | `OUT OF RANGE` | publishes a ramp that starts at the real reading and rises 20 °C per second (10 °C per 500 ms message) up to 160 °C | `cell1.rate_implausible` at once, `cell1.out_of_range` above 150 °C; the hot reading is kept while it is plausible, so the pack may go `CRITICAL` and `MITIGATING` on the way |

While a fault is active the **RGB LED is red**, the OLED shows `FAULT:<mode>` on the pressure line, and the serial console prints `Fault mode: STUCK` (and `Fault mode: NONE` on release). The payload and topics do not change (`device_id`, `seq`, `ts_ms`, `temp_c`), so the adapter and everything behind it treat the faulty board like any other cell 1. `seq` never goes backwards, because the adapter reads a drop as a reboot. During `DROPOUT` even a message on the on-demand topic does not publish.

The code is in `app/mqtt/fault_inject.c`: a small thread polls the buttons every 100 ms and the telemetry thread applies the requested mode once per cycle. The demo handlers for the buttons in `app/common/board_init.c` are overridden with empty ones, otherwise they would fight over the RGB LED. The ramp speed and cap can be changed at build time with `FAULT_RAMP_C_PER_S` and `FAULT_RAMP_MAX_C`.

### Judged Hardware Campaigns

The same three faults run as normal, judged campaigns, with you as the fault injector: the fault runner counts down, asks you to hold the button, logs `fault_injected` at that moment and asks you to release it. The evidence collector then judges the run (PASS / FAIL / INCONCLUSIVE), traces it to the safety case (SR-12 to SR-14) and writes the same record and bundle entry as for a simulated fault.

```bash
make hw                                        # the board is cell 1, the simulator fills cells 2-4
make campaigns-hardware                        # board_stuck, board_dropout, board_ramp
make campaign C=hardware/board_stuck           # follow the prompts on the terminal, hold the button the runner asks for
```

For more details on prompts, timing, and rules, see the [fault-injector README](../services/fault-injector/README.md#hardware-campaigns-judged-runs-with-the-physical-board).

For a free-form test (press whatever you like, nothing is judged) use the observe campaign:
```bash
make campaign C=manual/board_observe
```

It ends as `OBSERVED`. Every record also holds the OpenSOVD fault list from before and after the run (`diagnostics_before` / `diagnostics_after`, see [evidence collector documentation](../services/evidence-collector/README.md#evidence-record)), so a DTC that was already there is not mistaken for one raised by the run.

## Firmware Hardening (I2C)

The OLED and the sensors share one I2C bus, and a stuck transfer used to freeze the thread that made it. The `mqtt` app and the board support package now handle that:

| Change | Where |
|---|---|
| OLED transfers time out after 100 ms instead of waiting forever (`HAL_MAX_DELAY`) | `lib/mxchip_bsp/ssd1306/ssd1306.c` |
| The HTS221 and LPS22HB readiness check used a `static` timeout that ran out after a few calls and then checked nothing; it is local now | `lib/mxchip_bsp/stm_sensor/Src/hts221_read_data_polling.c`, `lps22hb_read_data_polling.c` |
| A failed raw read returns the last good value instead of a value computed from a zeroed buffer, which looked like a real, constant reading. For that, the sensors' register read now reports the I2C error | the same two files |
| If the I2C peripheral is not ready, it is re-initialised; if that does not help, the bus is recovered by clocking SCL up to 9 times as plain GPIO (PB8/PB9) and sending a STOP, which releases a slave that holds SDA low | `app/mqtt/i2c_recover.c`, called at the start of every telemetry cycle |

There is no I2C mutex: in the `mqtt` app only the telemetry thread uses the bus (the OLED and all sensors); the button thread only reads GPIO and `display_cmd.c` only stores the received command. Add a mutex if you add a second I2C user.


### Networking support
NetX Duo is a comprehensive TCP/IPv4 and v6 network stack. It offers built-in HTTP and MQTT clients, among other things.

If you need a local MQTT broker for testing, we recommend using Eclipse Mosquitto. Here is how to install it.

You will find the Eclipse ThreadX documentation here: [https://github.com/eclipse-threadx/rtos-docs](https://github.com/eclipse-threadx/rtos-docs)

**Ubuntu**
```
apt install mosquitto mosquitto mosquitto-clients
```

The mosquitto-clients package installs the `mosquitto_pub` and `mosquitto_sub` utilities.

**Windows**
```
winget install --id=EclipseFoundation.Mosquitto
```

The Windows installer provides the `mosquitto_pub` and `mosquitto_sub` utilities. The default installation directory is `Program Files\mosquitto` or `C:\Program Files\mosquitto`.

## Credits

The button fault injection, the I2C hardening of the firmware and the hardware campaigns were added by the **FEVengers team**, who worked on the same hackathon challenge independently: their repository is separate from this one, and these are features they came up with, built here against RoM's contracts (topics, payload, DTC names, safety case).
