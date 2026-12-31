# Prusa CORE One HT450 firmware (PT1000, 450 °C)

A fork of [Prusa-Firmware-Buddy](https://github.com/prusa3d/Prusa-Firmware-Buddy) **9.2.0** for a CORE One with a PT1000 hotend that is built for more than the 400 °C of the official HT hotend.

> ⚠️ **Safety**
>
> Printing at these temperatures can damage the printer and start a fire. You are responsible for validating the whole setup: heater, wiring, connectors, insulation, sensor and airflow. The firmware is provided as is, without any warranty.

## What is different from the official firmware

Since 7.0.0 the official firmware supports a PT1000 hotend (up to 400 °C) and detects it when the printer starts. This fork builds on that support and changes only what is needed for 450 °C:

| | Official 9.2.0 | This fork |
|---|---|---|
| Highest nozzle temperature | 400 °C | 450 °C |
| MAXTEMP error | 415 °C | 465 °C |
| Nozzle sensor sampling | 10-bit | 12-bit |
| Restart with the nozzle close to 450 °C | taken for the standard hotend | stays on the PT1000 |
| Full-screen print progress | remaining time | remaining time and **Next change in** |

*Next change in* is the time to the next filament change (M600) or pause (M601). It needs the `M73 C` lines that PrusaSlicer adds to the G-code when the print contains such a stop.

A standard hotend still works, and keeps its 290 °C limit.

## First start

1. The printer heats the nozzle for a few seconds to find out which hotend is installed. This can take 30 seconds.
2. If it asks whether **Standard** is the correct hotend and you have a PT1000, answer **No**. With the wrong type, the temperature readings are wrong.
3. Check that the displayed nozzle temperature matches the room temperature **before** heating.
4. Run the nozzle heater test in *Control → Calibrations & Tests*. Its limits are made for the official HT hotend, so a lighter heater block may heat too fast for it.

Above 300 °C the print fan is limited to 30 %, the same as in the official firmware.

## Building

```bash
# once: get the Wi-Fi images from the official release, the ESP SDKs cannot be installed on Windows
python utils/extract_esp_nic.py COREONE_COREONE+GEN2_firmware_9.2.0.bbf .dependencies/esp8266-nic-prebuilt-9.2.0

python utils/build_ht450.py --revision 1
```

The result is in `build-9.2.0/products`. Flash the `boot` variant. Unsigned firmware needs the broken appendix, see [Flashing Custom Firmware](#flashing-custom-firmware).

## Credits

- [Prusa Research](https://github.com/prusa3d/Prusa-Firmware-Buddy)
- [metacollin](https://github.com/metacollin/Prusa-Firmware-Buddy): the original PT1000 work
- jandslay: the HT450 port for the CORE One 6.3.4 and 6.4.0

The original README follows.

---

# Buddy
This repository includes source code and firmware releases for the Original Prusa 3D printers based on the 32-bit ARM microcontrollers.

The currently supported models are:
- Original Prusa MINI/MINI+
- Original Prusa MK3.5
- Original Prusa MK3.9
- Original Prusa MK4
- Original Prusa XL
- Prusa CORE One

## Getting Started

### Requirements

- Python 3.8 or newer
- system installation of Python's `requests` package (use either pip or your system package manager)

### Cloning this repository

Run `git clone https://github.com/prusa3d/Prusa-Firmware-Buddy.git`.

### Building (on all platforms, without an IDE)

Run `python utils/build.py`. The binaries are then going to be stored under `./build/products`.

- Without any arguments, it will build a release version of the firmware for all supported printers and bootloader settings.
- Use `--build-type` to select build configurations to be built (`debug`, `release`).
- Use `--preset` to select for which printers the firmware should be built.
- By default, it will build the firmware in "prerelease mode" set to `beta`. You can change the prerelease using `--prerelease alpha`, or use `--final` to build a final version of the firmware.
- Use `--host-tools` to include host tools in the build
- Find more options using the `--help` flag!

#### Examples:

Build the firmware for MINI and XL in `debug` mode:

```bash
python utils/build.py --preset mini,xl --build-type debug
```

Build the firmware for MINI using a custom version of gcc-arm-none-eabi (available in `$PATH`) and use `Make` instead of `Ninja` (not recommended):

```bash
python utils/build.py --preset mini --toolchain cmake/AnyGccArmNoneEabi.cmake --generator 'Unix Makefiles'
```

#### Windows 10 troubleshooting

If you have python installed and in your PATH but still getting cmake error `Python3 not found.` Try running python and python3 from cmd. If one of it opens Microsoft Store instead of either opening python interpreter or complaining `'python3' is not recognized as an internal or external command,
operable program or batch file.` Open `manage app execution aliases` and disable `App Installer` association with `python.exe` and `python3.exe`.

### Development

The build process of this project is driven by CMake and `build.py` is just a high-level wrapper around it. As most modern IDEs support some kind of CMake integration, it should be possible to use almost any editor for development. Below are some documents describing how to setup some popular text editors.

- [Visual Studio Code](doc/editor/vscode.md)
- [Vim](doc/editor/vim.md)
- [Eclipse, STM32CubeIDE](doc/editor/stm32cubeide.md)
- [Other LSP-based IDEs (Atom, Sublime Text, ...)](doc/editor/lsp-based-ides.md)

#### Contributing

If you want to contribute to the codebase, please read the [Contribution Guidelines](doc/contributing.md).

#### XL and Puppies

With the XL, the situation gets a bit more complex. The firmware of XLBuddy contains firmwares for the puppies (Dwarf, Modularbed and the HT controller of the 5-tool XL) to flash them when necessary. We support several ways of dealing with those firmwares when developing:

1. Build Dwarf/Modularbed/HT controller firmware automatically and flash it on startup by XLBuddy (the default)
    - The Dwarf, ModularBed & HT controller firmware will be built from this repo.
    - The puppies are going to be flashed on startup by the XLBuddy. The puppies have to be running the [Puppy Bootloader](http://github.com/prusa3d/Prusa-Bootloader-Puppy).
    - The HT controller lives in the sixth dwarf dock (reset line `dwarf6Reset`, bootloader address 0x10, Modbus address 0x20) and its bootloader reports hardware type 47. It is optional: an empty dock is simply skipped.

2. Use pre-built Dwarf/Modularbed/HT controller firmware and flash it on startup by xlBuddy
    - Specify the location of the .bin file with `DWARF_BINARY_PATH`/`MODULARBED_BINARY_PATH`/`HTCONTROLLER_BINARY_PATH`.
    - For example
    ```
    cmake .. --preset xl_release_boot -DDWARF_BINARY_PATH=/Downloads/dwarf-4.4.0-boot.bin
    ```

3. Do not include any puppy firmware, and do not flash the puppies by XLBuddy.
    ```
    -DENABLE_PUPPY_BOOTLOAD=NO
    ```
    - With the `ENABLE_PUPPY_BOOTLOAD` set to false, the project will disable Puppy flashing & interaction with Puppy bootloaders.
    - It is up to you to flash the correct firmware to the puppies (noboot variant).

5. Keep bootloaders but do not write firmware on boot.
    ```
    -DPUPPY_SKIP_FLASH_FW=YES
    ```
    - With the `PUPPY_SKIP_FLASH_FW` set to true, the project will disable Puppy flashing on boot.
    - You can keep other puppies that are not debugged in the same state as before.
    - Use puppy build config with bootloaders (e.g. `xl-dwarf_debug_boot`) on one or more puppies.
    - Recommend breakpoint at the end of `puppy_task_body()` to prevent buddy from resetting the puppy immediately when puppy stops on breakpoint.

See /ProjectOptions.cmake for more information about those cache variables.

#### Running tests
See the detailed testing guide in our [comprehensive testing guide].

[comprehensive testing guide]: tests/unit/README.md

## Flashing Custom Firmware

To install custom firmware, you have to break the appendix on the board. Learn how to in the following article https://help.prusa3d.com/article/zoiw36imrs-flashing-custom-firmware.

## Feedback

- [Feature Requests from Community](https://github.com/prusa3d/Prusa-Firmware-Buddy/labels/feature%20request)

## Credits

- [Marlin](https://marlinfw.org/) - 3D printing core driver
- [Klipper](https://www.klipper3d.org/) - input shaper code based on Klipper

## License

The firmware source code is licensed under the GNU General Public License v3.0 and the graphics and design are licensed under Attribution-NonCommercial-ShareAlike 4.0 International (CC BY-NC-SA 4.0). Fonts are licensed under different license (see [LICENSE](LICENSE.md)).
