# What is changed here

These files come from `examples/*/shared` in Raylib Lite Engine 0.1.1 (Espressif, Apache-2.0). The changes are ESPgotchi's, under the same licence. Everything not listed is as Espressif wrote it.

| File | Change |
|---|---|
| `boards/esp-mosaico/bmgr/esp_mosaico/board_peripherals.yaml` | The screen moves to SPI3, because the storage chip is wired to SPI2. Sound at 16 kHz with the microphone on, opened by the app itself |
| `boards/esp-mosaico/mosaico_video.c`, `.h` | Only the changed part of a frame is sent, and each transfer starts just behind the panel's own refresh, so nothing tears |
| `boards/esp-mosaico/mosaico_setup_imu.c`, `mosaico_hardware.h` | Acceleration to 8 g, and turning speed as well, from one read |
| `boards/esp-mosaico/board.c` | Motion readings go straight to the app at full precision, instead of through the game's event queue. Touch is read every 8 ms, not 12 |
| `boards/esp-mosaico/mosaico_hardware.c` | The vibration motor is found once, and driven with a call that works without the fade service |
| `boards/esp-mosaico/CMakeLists.txt`, `idf_component.yml`, `sdkconfig.defaults` | What those changes need, and paths that suit this folder |
| `common_components/examples_common/example_async_video.c`, `raylib_lite_example_async_video.h` | Changed areas, and the time between frames that really reached the panel |
| `common_components/examples_common/native_module_main.c`, `CMakeLists.txt` | The chip restarts itself if no picture reaches the panel for 8 s. The engine's statistics page, which took 130 ms, is off |
