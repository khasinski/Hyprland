# Workspace swipe prototype

This standalone Hyprland 0.56.2 plugin demonstrates a horizontal workspace gesture that can take over when a third or fourth finger lands during pointer motion or scrolling. Once the swipe has started, the remaining contacts can continue it until the last finger lifts. The device lookup targets the PIXA3854:00 093A:1343 touchpad used for the hardware trial.

Build with the matching Hyprland development files, Lua 5.4, pixman, libdrm, GoogleTest and CMake. From this directory run

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The tests exercise the contact and motion calculations. For a hardware check, start a two-finger scroll on a middle workspace, add a third finger and move sideways. Repeat with four fingers, reverse direction before release and lift the contacts one at a time. Check that an ordinary two-finger scroll and a vertical overview gesture still work on the same device.
