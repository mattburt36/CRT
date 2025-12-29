# CRT - Compact Radio Transmitter

A simple, lightweight Bluetooth Low Energy (BLE) beacon designed for tracking relay batons around a course to count laps automatically.

## Overview

The CRT (Compact Radio Transmitter) is a minimalist tracking device built for relay race events. It transmits periodic BLE advertisement packets that can be detected by receivers positioned around a course, enabling automatic lap counting as the baton passes each checkpoint.

### Key Features

- **Simple & Reliable**: Minimal design focused on doing one thing well - broadcasting its presence
- **Low Power**: BLE with 4-second advertising intervals for extended battery life
- **Compact**: Small form factor designed to be embedded in a relay baton
- **Extensible**: Hardware design allows for additional sensors to be mounted if needed

## Use Case

The primary application is relay race events where:
1. The CRT device is embedded in the relay baton
2. BLE receivers are positioned at strategic points around the course
3. As runners carry the baton past receivers, laps are automatically counted
4. No manual timing or counting required

## Hardware

The hardware schematics and PCB designs are available in the `hardware` branch of this repository. The design files are created in KiCad and include:

- Complete schematics
- PCB layout
- Gerber files for manufacturing

## Firmware

The firmware is built using the Zephyr RTOS and implements a simple BLE peripheral that:
- Advertises with device name "CRT001"
- Broadcasts every 4 seconds
- Operates in non-connectable mode for maximum simplicity

### Building

Requirements:
- Zephyr SDK
- CMake 3.20+

```bash
# Set up Zephyr environment
west build -b <your_board>
west flash
```

### Configuration

Key configuration options in `prj.conf`:
- `CONFIG_BT=y` - Enable Bluetooth
- `CONFIG_BT_PERIPHERAL=y` - Enable BLE peripheral role

## Future Enhancements

The hardware design supports additional sensors for potential future features:
- Accelerometer for motion detection
- Temperature sensor
- Battery level monitoring
- Impact detection

## License

Copyright © Hoptech

## Project Structure

```
CRT/
├── src/
│   └── main.c          # Main firmware application
├── CMakeLists.txt      # Build configuration
├── prj.conf            # Zephyr project configuration
└── README.md           # This file
```

---

**Hoptech Devices** - Making relay racing smarter, one lap at a time.
