# DebounceEncoder Project Documentation

## 1. Project Overview

`DebounceEncoder` is an `ATtiny13A` firmware project that reads a mechanical quadrature encoder and push switch, applies debounce/stability filtering, and outputs:

- `STEP` pulses on movement
- `DIR` level for rotation direction
- `SW_OUT` debounced switch level

The design targets robust operation with noisy mechanical contacts while keeping ISR load low.

## 2. Fusion Design Graphics

This section references exported Autodesk Fusion graphics for schematic, PCB, and 3D views.

### 2.1 Schematic

![DebounceEncoder Schematic](fusion/schematic.png)

### 2.2 PCB Top View

![DebounceEncoder PCB Top](fusion/pcb-top.png)

### 2.3 PCB Bottom View

![DebounceEncoder PCB Bottom](fusion/pcb-bottom.png)

### 2.4 3D Assembly View

![DebounceEncoder 3D Isometric](fusion/3d-isometric.png)

See `docs/fusion/README.md` for exact export names and placement.

## 3. Hardware Interface

### 3.1 Target MCU

- MCU: `ATtiny13A`
- Firmware clock assumption: `F_CPU = 9600000UL` (internal oscillator)

### 3.2 Signal Mapping

| Signal | AVR Pin | Direction | Logic / Meaning | Notes |
|---|---|---|---|---|
| `A` | `PB0` | Input | Encoder channel A | Pull-up enabled, active-low to GND |
| `B` | `PB1` | Input | Encoder channel B | Pull-up enabled, active-low to GND |
| `SW` | `PB2` | Input | Encoder push switch | Pull-up enabled, active-low to GND |
| `DIR` | `PB3` | Output | `1 = CW`, `0 = CCW` | Direction output |
| `SW_OUT` | `PB4` | Output | Debounced switch level | Mirrors debounced `SW` logic level |
| `STEP` | `PB5` | Output | Pulse on accepted movement | `PB5` is RESET by default |

Important: using `PB5` as GPIO requires programming the `RSTDISBL` fuse. Recovery then requires high-voltage programming.

## 4. Firmware Architecture

### 4.1 Execution Model

- `PCINT0_vect` ISR: captures latest instantaneous encoder `A/B` sample (`ab_last`)
- `TIM0_COMPA_vect` ISR: sets a `tick_flag` every 1 ms
- Main loop: when `tick_flag` is set, executes periodic service functions:
  - A/B debounce + quadrature decode
  - switch debounce
  - step pulse width service

This keeps interrupt handlers short and places most work in deterministic tick processing.

### 4.2 Quadrature Decode Flow

1. Instantaneous `A/B` is tracked in `ab_last`.
2. Stability dwell (`AB_DEBOUNCE_MS`) qualifies changes before publishing a new debounced state.
3. Transition validity and direction use `quad_delta(prev, curr)` lookup table.
4. `enc_accum` collects direction increments.
5. Threshold of `+2` or `-2` generates one `STEP` pulse and sets `DIR`.

Current threshold means one pulse per half-cycle (2 valid edges).

### 4.3 Switch Debounce Flow

- Input sample is compared with previous sample each 1 ms tick.
- If stable for `DEBOUNCE_MS`, the debounced state updates.
- `SW_OUT` is driven to the debounced level.

With pull-ups and active-low switch wiring:

- released switch -> logic `1`
- pressed switch -> logic `0`

### 4.4 Step Pulse Stretching

`pulse_step()` raises `STEP` and arms a pulse timer. `step_pulse_service()` keeps the pulse high for `STEP_PULSE_MS` and then clears it. This provides an observable/measurable pulse rather than a CPU-cycle blip.

## 5. Timing and Tunables

| Symbol | Value | Function |
|---|---|---|
| `TICK_MS` | `1` | Base tick period |
| `OCR0A_TICK` | `149` | Timer0 compare for 1 ms at 9.6 MHz, /64 prescaler |
| `AB_DEBOUNCE_MS` | `2` | Stability dwell for encoder A/B |
| `DEBOUNCE_MS` | `5` | Stability dwell for switch |
| `STEP_PULSE_MS` | `1` | STEP pulse width |

To tune behavior:

- Increase `AB_DEBOUNCE_MS` for noisier encoders.
- Increase `DEBOUNCE_MS` for noisy push switches.
- Use threshold `4` (in code) for one pulse per full detent.

## 6. Build and Flash

### 6.1 Command-Line Build

From repo root:

```bash
make all
```

Outputs:

- `debug/output/DebounceEncoder.elf`
- `debug/output/DebounceEncoder.hex`

### 6.2 Flash

```bash
make flash PORT=COM3 PROGRAMMER=stk500v2 MCU=attiny13a
```

Variables:

- `PORT`: programmer serial port
- `PROGRAMMER`: avrdude programmer type
- `MCU`: device type passed to avrdude/compiler

### 6.3 Clean

```bash
make clean
```

### 6.4 VS Code Tasks

Configured tasks (`.vscode/tasks.json`):

- `Build AVR`
- `Flash AVR` (depends on build)
- `Clean AVR`

## 7. Validation Checklist

1. Build passes without warnings or errors.
2. On clockwise rotation: `DIR = 1`, `STEP` pulses.
3. On counter-clockwise rotation: `DIR = 0`, `STEP` pulses.
4. On switch press/release: `SW_OUT` follows debounced state.
5. Pulse width on `STEP` matches `STEP_PULSE_MS`.
6. No false steps when encoder is stationary.

## 8. Project Structure

```text
DebounceEncoder/
|- main.c
|- Makefile
|- README.md
|- docs/
|  |- PROJECT_DOCUMENTATION.md
|  |- fusion/
|     |- README.md
|     |- schematic.png        (export from Fusion)
|     |- pcb-top.png          (export from Fusion)
|     |- pcb-bottom.png       (export from Fusion)
|     |- 3d-isometric.png     (export from Fusion)
|- debug/
   |- compile_commands.json
   |- compile_flags.txt
   |- output/
      |- DebounceEncoder.elf
      |- DebounceEncoder.hex
```

## 9. Notes and Constraints

- This firmware expects active-low wiring to GND with pull-ups enabled.
- `PB5` (`STEP`) is only available as output when reset is disabled via fuse.
- If clock/fuses are changed, revisit timer compare and debounce constants.
