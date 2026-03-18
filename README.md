# head_motor

## Overview
`head_motor` contains ESP32 firmware that subscribes to ROS 2 micro-ROS topics and moves two servos (pan/tilt) for robot head tracking.

## Repository Structure
- `platformio.ini` – PlatformIO environment + micro-ROS transport config
- `src/main.cpp` – firmware entry point, subscriptions, and servo control logic
- `include/`, `lib/` – optional headers/libraries
- `test/` – PlatformIO test scaffolding