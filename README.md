# Indoor Environmental Monitoring Unit

An embedded monitoring unit for a commercial building, written in C for an **STM32F401VE** and simulated in **Proteus**. It reads temperature, light and humidity, shows one reading at a time on a 16×2 LCD, and signals normal and warning conditions with four LEDs and a buzzer.

Built for **COE 241L – Microcontrollers: Programming & Interfacing Lab** at the American University of Sharjah.

![Block diagram](docs/block-diagram.png)

## Requirements

- **Proteus VSM Studio.** This project was developed and tested in simulation only; it has not been run on physical hardware.

## What it does

- Reads three analog sensors with the ADC: a **TC1047A** (temperature), an **APDS-9002** (ambient light) and an **HIH-5030** (relative humidity).
- Classifies temperature and humidity as **Low / Normal / High**, and light as **Dark / Bright**.
- Shows the selected reading with units on the first LCD line and its status on the second.
- Keeps monitoring **all** sensors in the background, so the LEDs update even when a sensor is not the one on the display.
- Runs only while the main push button is held. Releasing it clears the LCD and turns off all LEDs and the buzzer.
- Plays a startup animation: "Initializing" with dots added one at a time while the LEDs sweep back and forth.

## Hardware (Proteus model)

| Function | Part | Pin |
|---|---|---|
| Temperature sensor | TC1047A | PC0 (ADC1 IN10) |
| Light sensor | APDS-9002 with 1 kΩ pull-up | PC1 (ADC1 IN11) |
| Humidity sensor | HIH-5030 | PC2 (ADC1 IN12) |
| Main ON/OFF button | Push button | PC13 |
| Selector bit 1 (MSB) | Push button | PC12 |
| Selector bit 0 (LSB) | Push button | PC11 |
| LED 1 – system status | LD1 | PA4 |
| LED 2 – hot and dark | LD1 | PA5 |
| LED 3 – one out-of-range | LD1 | PA6 |
| LED 4 – hot and humid | LD1 | PA7 |
| Buzzer | 2N2222 driver, 5 V supply, 1N4007 diode | PA9 |
| LCD (LM016L) | RS, E | PA8, PA10 |
| LCD data | D4 to D7 | PB3, PB4, PB5, PB10 |

The buttons are active-low, with 4.7 kΩ pull-ups and 470 Ω series resistors. The ADC reference (VREF) and the humidity sensor supply (VS) are both 3.3 V.

## Controls

The main button (PC13) is hold-to-run. The other two buttons form a 2-bit selector (1 = pressed):

| PC12 | PC11 | Shown on LCD |
|---|---|---|
| 0 | 0 | Temperature in °C |
| 0 | 1 | Relative humidity |
| 1 | 0 | Light level |
| 1 | 1 | Temperature in °F |

## Conversions and thresholds

Every ADC reading (12-bit, 0 to 4095) is first converted to a voltage: `V = (ADC / 4095.0) × VREF`.

| Quantity | Equation |
|---|---|
| Temperature (TC1047A) | `T (°C) = (Vout − 0.5) / 0.01` |
| Fahrenheit (display only) | `°F = °C × 9/5 + 32` |
| Humidity (HIH-5030) | `RH (%) = ((Vout / VS) − 0.1515) / 0.00636` |

| Condition | Rule |
|---|---|
| Temperature Low | below 20 °C |
| Temperature Normal | 20 °C to 26 °C, both inclusive |
| Temperature High | above 26 °C |
| Humidity Low | below 30 %RH |
| Humidity Normal | 30 % to 60 %RH, both inclusive |
| Humidity High | above 60 %RH |
| Dark | light-sensor voltage above 3.27 V |

**Why these values**
- **Temperature:** 20 to 26 °C is a typical comfort range for occupied commercial space. Classification always uses the Celsius value, so the same limits apply when the display shows °F.
- **Light:** the APDS-9002 is wired with a pull-up, so its output voltage *falls* as light increases and is highest in the dark. The 3.27 V threshold was found by sweeping the sensor's light level in Proteus and recording the voltage on PC1.
- **Humidity:** the boundaries come from the project brief, with 30 % and 60 % counting as Normal.
- **Rounding:** temperature and humidity are rounded to 0.1 before they are compared with the limits, so the number on the display and its status always agree.

## LED and buzzer rules

| Output | Turns on when |
|---|---|
| LED 1 | The system is running (after the startup animation) |
| LED 2 | Temperature is High **and** it is Dark |
| LED 3 | **Exactly one** of temperature or humidity is outside Normal (off if both are) |
| LED 4 | Temperature is High **and** humidity is High |
| Buzzer | The sensor **currently shown on the LCD** is outside its Normal range. The light sensor never sounds the buzzer |

## How the firmware works

The program is one endless loop. On every pass it:

1. Checks the main button. If released, it switches everything off and starts the next pass.
2. Runs the startup animation if the system has just been switched on.
3. Reads and converts all three sensors.
4. Evaluates every sensor condition and updates the four LEDs.
5. Reads the selector buttons and writes the selected reading and status to the LCD.
6. Turns the buzzer on or off for the selected sensor.

**ADC (single-conversion mode).** `ADC1_Init(0, 1, 7)` is called once before the loop (12-bit, longest sample time). Before each read, the code writes the channel number (10, 11 or 12) into `ADC1->SQR3` and calls `Read_ADC1()`. This avoids re-initialising the ADC three times per loop pass.

**Button debouncing.** `is_button_pressed()` returns "not pressed" immediately if the pin is high. If the pin is low, it waits 30 ms and reads again, and reports "pressed" only if the pin is still low.

**LCD.** The code overwrites the previous text instead of clearing the screen every pass, which avoids flicker. `lcd_putf()` truncates rather than rounds, so a small value is added before printing.

## Test cases

| Test | Expected result |
|---|---|
| Humidity below 30 % | Low, buzzer on (humidity selected), LED 3 on |
| Humidity at 30 % | Normal, buzzer off |
| Humidity at 60 % | Normal, buzzer off |
| Humidity above 60 % | High, buzzer on |
| High temperature, mode 11 | °F shown with status High, buzzer on |
| Temperature and humidity both High | LED 4 on, LED 3 off |
| Dark room and High temperature, mode 10 | Dark shown, LED 2 on, buzzer off |
| Release main button | LCD clear, all LEDs and buzzer off |

Screenshots of these tests are in the project report in `docs/`.

## Running the project

1. Open `proteus/ARM_Project_Template_Students.pdsprj` in Proteus VSM Studio. It contains the schematic, the course's LCD and ADC drivers, and `main.c`.
2. Build the firmware and start the simulation.
3. Hold PC13 to start the system, and use PC12 and PC11 to choose what the LCD shows. Change the sensor settings in Proteus to see the status, LEDs and buzzer react.

`src/main.c` is a readable copy of the application code that is inside the project. If the two ever differ, the code in the Proteus project is the one that was simulated.

## Repository contents

```
.
├── proteus/
│   └── ARM_Project_Template_Students.pdsprj   # complete Proteus project
├── src/
│   └── main.c                                 # readable copy of the application code
├── docs/
│   ├── block-diagram.png
│   ├── schematic.png
│   └──  screenshots/                           # simulation screenshots
├── .gitignore
└── README.md
```

## Known limitations and ideas

- **ADC resolution:** one count of the 12-bit ADC is about 0.08 °C for the TC1047A, so a displayed temperature can differ from the sensor setting by one step.
- **Humidity offset:** the displayed humidity read slightly below the sensor setting, so a small calibration offset is added after rounding. The Proteus model's built-in temperature correction is a likely cause.
- **Polling and blocking delays:** the loop is polled and uses blocking delays for debouncing and the animation.
- **Possible improvements:**
  - ADC scan mode with DMA, so all three channels are converted automatically.
  - Interrupts for the buttons and a timer for sampling.
  - Averaging and hysteresis around the thresholds to stop the status and buzzer toggling at a limit.
  - Temperature compensation for the HIH-5030 (its equation is specified at 25 °C).

## Acknowledgements

The Proteus template, the LCD and ADC drivers and the compatibility header were provided by the course (COE 241L, American University of Sharjah). The application code in `main.c` is the work of the authors.
# indoor-environmental-monitor-stm32
