# Midnight Sun Telemetry Replay

Desktop application for viewing CAN telemetry from car SD-card logs.

## Requirements

- A C++17 compiler
- CMake 3.16 or newer
- Qt 6 with the Widgets module

## Build from source

Run these commands from the FWXVI repository root. CMake embeds the repository's
system CAN database and the replay-specific CAN definitions in the app.

```sh
cmake -S telemetry-replay -B telemetry-replay/build
cmake --build telemetry-replay/build --config Release
```

## Downloads

[Download prebuilt packages from Google Drive](https://drive.google.com/drive/folders/1iRqTesJolsoyPd42WkKSLFo6zUHbYRG_?usp=sharing).
