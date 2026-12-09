# AgroBot – Soil, Water and Crop Management

## Project overview
AgroBot is a smart farming robot concept designed to collect soil and environmental data, support irrigation management, provide crop-related guidance, and allow remote robot control.

The uploaded project presentation describes:
- ESP32 microcontroller
- Soil moisture, pH and temperature sensing
- Water-arrival/flow detection and irrigation management
- Remote robot movement through a website
- Farmer-facing sensor information and crop suggestions
- Proposed AI camera and weed-cutter attachments

## Repository contents
- `AgroBot.ino` – ESP32 Arduino starter firmware
- `README.md` – project overview and setup notes

## Prototype features in this firmware
- Reads analog soil moisture and pH interface outputs
- Reads temperature using a DHT22
- Counts pulses from a water flow sensor
- Automatically turns irrigation relay on/off using configurable thresholds and a runtime safety limit
- Hosts a simple local web dashboard
- Provides basic remote movement commands for an L298N-style motor driver

## Hardware assumptions
This starter code assumes:
- ESP32 DevKit-style board
- Capacitive analog soil moisture sensor
- pH interface board with analog output
- DHT22 temperature sensor
- Digital pulse water flow sensor
- Relay module for pump control
- L298N-compatible motor driver

These are assumptions for a starter implementation. Confirm that they match your actual hardware before connecting or uploading.

## Pin mapping (default in code)
| Function | ESP32 GPIO |
|---|---:|
| Soil moisture analog | 34 |
| pH analog | 35 |
| DHT22 data | 4 |
| Flow sensor pulse | 27 |
| Pump relay | 26 |
| Left motor IN1/IN2 | 16 / 17 |
| Right motor IN1/IN2 | 18 / 19 |
| Motor enable PWM | 21 / 22 |

## Setup
1. Install Arduino IDE.
2. Install ESP32 board support in Boards Manager.
3. Install the `DHT sensor library` and its dependency `Adafruit Unified Sensor`.
4. Open `AgroBot.ino`.
5. Replace `YOUR_WIFI_NAME` and `YOUR_WIFI_PASSWORD`.
6. Verify pin assignments and relay polarity.
7. Select your ESP32 board and upload.
8. Open Serial Monitor at `115200` baud.
9. Open the printed local IP address in a browser connected to the same Wi-Fi.

## Calibration and safety
- Calibrate the moisture sensor using readings from your own dry and wet soil.
- Calibrate the pH interface using suitable buffer solutions and the sensor manufacturer's equation. The code's pH conversion is only a placeholder.
- The crop suggestion rules are illustrative and are not agronomic advice.
- Check relay active level before connecting a pump.
- Use a suitable external supply and driver for pumps and motors. Never power them from ESP32 GPIO pins.
- Test pump and robot movement with wheels lifted and the water system safely disconnected first.
- Add authentication and secure network handling before exposing any controls outside your trusted local network.

## Current limitations
This firmware does not implement AI camera pest detection, pesticide spraying, weed cutting, a cloud Firebase database, or real crop recommendation models. Those are described in the presentation but require additional hardware/software integration.
