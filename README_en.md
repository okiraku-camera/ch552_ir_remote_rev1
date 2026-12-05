# CH552 IR Remote Control rev.1

[日本語](./README.md) | English

![IR Remote](assets/ch552_ir_remote_1.jpg)

A battery-powered infrared remote control built with a CH552G and MX switches. Pressing a key wakes the MCU from sleep and sends a 38 kHz infrared signal in the NEC format.

It runs on two alkaline batteries (AAA or AA) and is designed for **low current consumption in battery mode**. Using the following CH552G features, the standby current drops to about 4 µA for the chip alone.

- **Deep sleep and key wake-up**: While idle, the MCU sleeps by setting the `PD` bit of the `PCON` register, and wakes up when P1.4 (`SW_STATE`) goes LOW.
- **Internal 3.3 V LDO off**: In battery mode, an external boost converter supplies 3.3 V, so the internal LDO is turned off with the `bLDO3V3_OFF` bit of the `GLOBAL_CFG` register.
- **Unused functions off**: The ADC and the analog comparator are disabled, and unconnected I/O pins are fixed to output LOW.

When connected over USB Type-C, the remote stays awake all the time. You can then write the firmware over USB and get debug output of key presses and transmitted commands.

## Contents

- [Repository layout](#repository-layout)
- [Hardware](#hardware)
- [PCB and assembly](#pcb-and-assembly)
- [Firmware](#firmware)
- [Build and upload](#build-and-upload)
- [Possible extensions](#possible-extensions)
- [License](#license)

## Repository layout

| Item | Path |
| --- | --- |
| Schematic | [`ch552_ir_rc_rev1.kicad_sch`](./ch552_ir_rc_rev1.kicad_sch) |
| PCB | [`ch552_ir_rc_rev1.kicad_pcb`](./ch552_ir_rc_rev1.kicad_pcb) |
| KiCad project | [`ch552_ir_rc_rev1.kicad_pro`](./ch552_ir_rc_rev1.kicad_pro) |
| Sketch | [`ch552_ir_rc1/ch552_ir_rc1.ino`](./ch552_ir_rc1/ch552_ir_rc1.ino) |
| Custom symbols and footprints | [`lib/`](./lib/) |

## Hardware

### Circuit overview

| Block | Parts | Role |
| --- | --- | --- |
| MCU | CH552G (SOP-16) | Key input, IR signal generation, USB CDC |
| Power selection | Slide switch IS-2235 (SW1) | Selects the power source (ON = battery, OFF = USB) |
| Boost converter | AE-XCL103-3V3 (U2) | Generates 3.3 V from the battery voltage |
| IR transmitter | IR LED (L53F3BT, fit either LED1 or LED2), 2SC1815GR (Q1) | P1.7 of the CH552G drives the transistor |
| Keys | MX switches ×5 (SW10–SW14) | User input |
| Wake-up | BAT54TW ×2 (U3, U4), R9 1 kΩ, C3 1 µF | Diode-ORs all keys so that a key press pulls `SW_STATE` LOW. R9 and C3 form an RC filter on `SW_STATE` |
| USB | USB Type-C (J1), two 5.1 kΩ CC resistors | Power, firmware upload, debugging |
| Auxiliary | Status LED (LED3, R8 330 Ω), BOOT1 / RST1 headers | Operation indicator, operations during firmware upload |

![Schematic](./assets/ch552_ir_rc_rev1_sch.png)

*Figure 1: Schematic*

### Power

- With the switch **ON (battery side, VBAT)**, the remote runs on batteries. VSRC is held LOW by an external resistor, and the sketch concludes that it is in battery mode.
- **When connected over USB, set the switch to OFF (USB side).** VSRC goes HIGH, and the sketch detects USB operation and enables USB CDC.
- SW1 switches two circuits at the same time. On the battery side, it connects the boost converter output (`V33`) to the VCC and the 3.3 V pin (`3V3`) of the CH552G. On the USB side, it connects `VBUS` (+5 V) to VCC and VSRC to the `3V3` pin (the output of the CH552G internal 3.3 V regulator appears on VSRC, so P3.3 goes HIGH).
- The IR LED supply (the same as the CH552G VCC) is +5 V on USB and +3.3 V on batteries. The LED series resistor is chosen for +3.3 V.
- **In VBAT mode, the internal 3.3 V regulator of the CH552G is not needed.** The boost converter (see below) supplies 3.3 V, so the sketch turns off the internal regulator at startup. Note that the internal regulator can supply only about 30 mA.

#### IR LED current and resistor power dissipation

The current path during IR transmission is `VCC → Q1 (2SC1815GR) collector → emitter → R7 (33 Ω) → L53F3BT (LED1 or LED2) → GND`. Q1 is an emitter follower, and its base is driven from the CH552G `IR_OUT` (P1.7) through R6 (1 kΩ). LED1 and LED2 are alternative footprints; only one is fitted at a time.

Let `V_F` be the LED forward voltage, `V_BE` be Q1's base-emitter voltage, `h_FE` be Q1's DC current gain, and `V_OH` be the CH552G HIGH output voltage. The peak LED current can be approximated as follows. The base current `I_IR / (h_FE + 1)` drops voltage across R6, so R6 acts as `R6 / (h_FE + 1)` in series with R7.

```text
I_IR ≈ (V_OH - V_BE - V_F) / (R7 + R6 / (h_FE + 1))
```

Using representative values of `V_OH = VCC`, `V_BE = 0.7 V`, `V_F = 1.2 V`, and `h_FE = 100` (assumed at high current) gives `R7 + R6 / (h_FE + 1) ≈ 33 + 9.9 ≈ 43 Ω` and the following:

| Supply | IR LED current (peak) | With `V_OH = VCC - 0.4 V` |
| --- | ---: | ---: |
| Battery mode (VCC = 3.3 V) | approx. 33 mA | approx. 23 mA |
| USB mode (VCC = 5 V) | approx. 72 mA | approx. 63 mA |

The right column uses the lower bound of `V_OH` guaranteed by the CH552G datasheet (`VCC - 0.4 V`). The base current is below 1 mA, so the actual `V_OH` drop is smaller, and the actual current is expected to lie between the two columns. In USB mode, the GPIO HIGH output also rises with VCC, so the LED current is higher than in battery mode.

This is an estimate based on representative values; a 0.1 V change in `V_F` changes the current by about 2.3 mA. The actual current varies with the LED `V_F`, Q1's `V_BE` and `h_FE`, and `V_OH`.

R7's peak power dissipation is approximately 0.036 W in battery mode and 0.17 W in USB mode. However, the 38 kHz carrier duty cycle is approximately 19.2%, so the average power during carrier transmission is approximately 0.007 W and 0.033 W, respectively. Q1's collector-emitter voltage is approximately 1.0 V in battery mode and 1.4 V in USB mode, giving a peak dissipation of approximately 0.033 W and 0.10 W. The collector current is within the 150 mA maximum of the 2SC1815.

When `IR_OUT` (push-pull output) is HIGH, the base current is `I_IR / (h_FE + 1)`, approximately 0.3 mA in battery mode and 0.7 mA in USB mode. Q1 has its collector connected to VCC and is used as an emitter follower that does not saturate, so the base current is not `(VCC - 0.7 V) / R6`. The LED current above is the value while the 38 kHz carrier is HIGH; the average current over the complete signal is lower according to the carrier duty cycle.

#### IR LED charge per button press

When a button press is accepted, the sketch sends one frame without a repeat frame. The carrier is active for 41 units per frame: 16 units for the header, 24 units for the custom code (8 bits, `0x3a`), command (8 bits), and inverted command (8 bits), and 1 unit for the stop mark.

At the 12 MHz setting, the carrier period is approximately `5 + 21 = 26 µs` and its HIGH time is approximately 5 µs, giving a duty cycle of about 19.2%. Assuming a 33 mA battery-mode LED peak current, the LED charge is:

```text
Carrier-active time = 41 × 560 µs = 22.96 ms
LED-on time         = 22.96 ms × 5 / 26 ≈ 4.42 ms
Charge              = 33 mA × 4.42 ms / 3,600,000
                    ≈ 0.000040 mAh (one transmission)
```

The charge is the same for each command because the number of LED marks is the same. SW10, SW11, SW12, and SW14 therefore use approximately `0.000040 mAh` on the LED side per press; SW13 sends no IR and uses `0 mAh`. This is the charge through the LED and R7, not the battery charge itself.

Besides the LED, the CH552G (12 MHz, typically 3 mA and at most 5 mA at 3.3 V) and the status LED3 (R8 330 Ω, approximately 4 mA assuming `V_F` of about 2 V) draw current while a key is processed, regardless of the carrier. The sketch keeps them active during the debounce of about 20 ms, the frame transmission of about 54 ms (97 units), and the key-release wait of at least 20 ms, so approximately 7 mA flows for at least about 95 ms (about 0.0002 mAh). This is larger than the LED charge, and it grows by about 0.002 mAh per second while the key is held down. In addition, the battery-side charge through the boost converter is about 2.6 times the 3.3 V-side value (assuming a 1.5 V battery and 85% conversion efficiency).

#### Estimated battery life

Assume a battery capacity of 800 mAh and 10 button presses per day, with each press taking the minimum time (key processing finishing in about 95 ms). The standby current is the sum of about 4 µA for the CH552G and the quiescent current (Iq) of the [boost converter](#boost-converter-ae-xcl103-3v3) (typically 26 µA, at most 40 µA): approximately 30 µA typically and approximately 55 µA at most (including the CH552G maximum of 15 µA).

```text
One press (3.3 V side)   = LED 0.000040 mAh + CH552G and LED3 7 mA × 95 ms ≈ 0.000185 mAh
                         ≈ 0.00023 mAh
One press (battery side) = 0.00023 mAh × 2.6 ≈ 0.0006 mAh
Presses per day          = 0.0006 mAh × 10 = 0.006 mAh
Standby per day (typ.)   = 0.030 mA × 24 h = 0.72 mAh
Standby per day (max.)   = 0.055 mA × 24 h = 1.32 mAh
```

| Standby current | Consumption per day | Battery life |
| --- | ---: | ---: |
| Typical (approx. 30 µA) | approx. 0.73 mAh | approx. 1,100 days (approx. 3.0 years) |
| Maximum (approx. 55 µA) | approx. 1.33 mAh | approx. 600 days (approx. 1.7 years) |

Button presses consume about 0.006 mAh per day, less than 1% of the total. The life is determined almost entirely by the standby current, so the quiescent current of the boost converter matters most. This estimate assumes the full capacity is usable and does not include battery self-discharge or capacity changes with temperature. The measurement condition of Iq differs from actual boost operation, so measure the actual standby current to confirm.

#### Boost converter AE-XCL103-3V3

In VBAT mode, 3.3 V comes from the step-up DC-DC converter [AE-XCL103-3V3](https://akizukidenshi.com/catalog/g/g116116/) from Akizuki Denshi (uses the TOREX XCL103, 3.3 V output). The input and output capacitors are already mounted, so you only need to wire IN, GND and OUT. It has the following advantages.

- **Keeps 3.3 V as the batteries run down**: Startup needs 0.9 V, but once started, the converter keeps outputting 3.3 V down to the IC operation hold voltage of 0.65 V. It keeps working even when the voltage of the two batteries falls below 1.0 V, so the batteries can be used almost completely (the hold voltage is from the [XCL102/XCL103 datasheet](https://akizukidenshi.com/goodsaffix/XCL102-103-j.pdf)).
- **Constant voltage regardless of battery voltage**: The CH552G and the IR LED driver get the same 3.3 V from fresh to depleted batteries.
- **Efficient even at light load**: The automatic PWM/PFM switching control (XCL103) works efficiently from light loads, such as standby with no key pressed, to heavy loads, such as IR transmission.
- **Enough current**: According to the module specifications (measured values), the output current is 100 mA at 0.9 V input and 250 mA at 1.5 V input.
- **Few parts**: The inductor and capacitors required for the boost circuit are already on the module, so no external parts are needed for it.

The maximum input voltage is 3.3 V. Two alkaline batteries (about 3.2 V when new) are within this range.

The XCL103 itself has a quiescent current (Iq) of typically 26 µA and at most 40 µA in its datasheet (condition: VOUT = VBAT = VOUT(T) + 0.5 V). The standby current of the whole board in battery mode is therefore larger than the approximately 4 µA of the CH552G alone.

### Pin assignment

The Arduino pin numbers in the sketch follow the CH55xduino convention: the port number followed by the bit number, such as `P1.7` → `17` and `P3.2` → `32`.

| Signal | Port | Pin number | Description |
| --- | --- | ---: | --- |
| IR_OUT | P1.7 | 17 | IR driver output |
| SW_STATE | P1.4 | 14 | OR of all keys. LOW wakes the MCU from sleep and means that some key is pressed |
| VSRC | P3.3 | 33 | Power source detection. HIGH = USB, LOW = battery |
| LED_INDICATOR | P3.0 | 30 | Status LED |
| SW10 | P3.2 | 32 | IR command `0xc1` (weak) |
| SW11 | P1.5 | 15 | IR command `0xa1` (medium) |
| SW12 | P1.6 | 16 | IR command `0x81` (strong) |
| SW13 | P1.1 | 11 | The press is detected, but no IR signal is sent (on USB, "no IR command" is printed) |
| SW14 | P3.1 | 31 | IR command `0x0d` (stop) |

The keys use the internal pull-ups and read LOW when pressed. P3.4 (pin number 34) is not connected and is fixed to output LOW.

## PCB and assembly

- The remote consists of a single PCB, with no switch plate.
- The front side holds the MX switches (SW10–SW13 use 1.00 U footprints, SW14 a 1.50 U footprint), the status LED (LED3) and the BOOT1 / RST1 headers.
- The back side holds the CH552G, the USB connector, the power parts (SW1, boost converter, battery connector), the IR LEDs and the driver, and so on.
- The PCB is screwed to the enclosure, and the battery holder is mounted inside the enclosure or in an external case.

If KiCad cannot find the custom symbols or footprints, register [`lib/`](./lib/) as a library.

## PCB appearance

![PCB back side (B)](./assets/ch552_ir_rc_rev1_pcb1.png)

*Figure 2: PCB back side (B.Cu)*

![PCB front side (F)](./assets/ch552_ir_rc_rev1_pcb2.png)

*Figure 3: PCB front side (F.Cu)*

## Firmware

[`ch552_ir_rc1.ino`](./ch552_ir_rc1/ch552_ir_rc1.ino) is a sketch for CH55xduino.

- **Transmission format**: NEC format (38 kHz carrier, 560 µs unit time). It sends the custom code `0x3a`, the command, and the inverted command.
- **Key input**: To suppress contact bounce, a press is accepted after 5 consecutive LOW readings taken at 5 ms intervals. SW13 is detected but nothing is sent.
- **Battery mode**: After transmitting, the MCU waits for the key to be released and then enters deep sleep. The internal 3.3 V LDO is turned off at startup.
- **USB mode**: The MCU never sleeps, and prints the key number and the transmitted command over USB CDC.
- **Clock**: 12 MHz (internal oscillator). The carrier delay values support 12, 16 and 24 MHz.

## Build and upload

### Requirements

- Arduino CLI (1.6.0)
- Visual Studio Code with Arduino for Visual Studio Code 0.8.0. Any editor is fine as long as arduino-cli works.
- CH55xduino board package 0.0.26 ([release page](https://github.com/DeqingSun/ch55xduino/releases/tag/0.0.26)).
- Git for Windows, to avoid the "Bash wrapper error" on Windows (see below).

Install the board package by adding the following URL to the additional board manager URLs of the Arduino IDE.

```text
https://raw.githubusercontent.com/DeqingSun/ch55xduino/ch55xduino/package_ch55xduino_mcs51_index.json
```

### Board settings

Use the settings shown below.

![Board settings in the Arduino IDE](./assets/arduino_board_config.png)

*Figure 4: Board settings in the Arduino IDE*

### Building with Arduino CLI

Run the following in the repository root.

```powershell
$fqbn = "CH55xDuino:mcs51:ch552:clock=12internal,usb_settings=usbcdc,upload_method=usb,bootloader_pin=p36"

arduino-cli compile --fqbn $fqbn --output-dir ch552_ir_rc1/build ch552_ir_rc1
arduino-cli upload --fqbn $fqbn --port COM4 ch552_ir_rc1
```

The build output goes to `ch552_ir_rc1/build/`, as specified by --output-dir.

In VS Code, choosing `Arduino: Verify` in the command palette runs the same command line.

### Bash wrapper error on Windows

With Arduino CLI 1.5 or later and CH55xduino 0.0.26, the SDCC wrapper (`sdcc.sh`) uses Bash array syntax, so the build may fail with the following error under the default BusyBox `ash`.

```text
syntax error: unexpected "(" (expecting "fi")
```

To use the Bash from Git for Windows, create the following file.

```text
C:\Users\<user name>\AppData\Local\Arduino15\packages\CH55xDuino\hardware\mcs51\<version>\platform.local.txt
```

```text
compiler.wrapper.path.windows=C:/Program Files/Git/bin/bash.exe" "{runtime.tools.MCS51Tools.path}/wrapper
```

The setting is effective if the commands in the build log start with `bash.exe .../wrapper/sdcc.sh`. If Git is installed elsewhere, adjust the path of `bash.exe`. Use `platform.local.txt` because a direct edit of `platform.txt` is overwritten when the package is updated.

## Possible extensions

The current sketch is built for a specific device and sends a fixed command for each key. The hardware has five keys and an IR LED output, so the firmware alone can turn it into a general-purpose IR remote control.

- **Table of transmit codes**: Collect the custom code and the command of each key in a table, such as an array of structures. Currently the custom code `0x3a` is written directly in [`send_command()`](./ch552_ir_rc1/ch552_ir_rc1.ino), and the commands are held in `command_data[]`. If the custom code is also part of the table, each key can control a different device.
- **Check digit calculation**: Currently only the inverted command is appended. If the firmware computes a check digit (such as a checksum) from the transmit code according to the format of the target device, a single code is enough to build the frame to send.
- **Other formats**: Separating the transmitter from the fixed NEC processing would allow other formats to be supported.

![IR Remote](assets/ch552_ir_remote_2.jpg)

## License

| Item | License |
| --- | --- |
| Hardware design (except `lib/`) | [CERN-OHL-P-2.0](https://ohwr.org/cern_ohl_p_v2.txt) |
| Firmware and other software | MIT |
| [`lib/`](./lib/) | See [`lib/LICENSES.txt`](./lib/LICENSES.txt) |

See [`LICENSE`](./LICENSE) for details. Third-party documents (such as datasheets) follow their own licenses.
