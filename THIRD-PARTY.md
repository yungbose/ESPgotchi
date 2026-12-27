# Third-party software

Nothing here is copied into this repository except the two items in [NOTICE](NOTICE). A firmware build downloads the rest, and you accept their terms when you distribute a built firmware. Versions are those of the build measured in [docs/measurements.md](docs/measurements.md); each licence was read in the component's own licence file.

| Component | Version | Licence |
|---|---|---|
| [ESP-IDF](https://github.com/espressif/esp-idf), at the commit the Mosaico toolkit pins | `7b9cc1ac79f8` | Apache-2.0, with its own list of parts |
| [raylib-lite-engine](https://github.com/espressif2022/raylib-lite-engine) | 0.1.1 | Apache-2.0. Contains raylib 6.0 (zlib/libpng) |
| ESP-Iris (`esp_iris`), from [esp-mosaico-utils](https://github.com/esp-mosaico/esp-mosaico-utils) | 0.2.0 | Apache-2.0 |
| `mosaico_nand_storage`, and the rest of [esp-mosaico-bsp](https://github.com/esp-mosaico/esp-mosaico-bsp) | 0.2.1 | Apache-2.0 |
| `espressif/esp_display_present`, `esp_lcd_co5300`, `esp_lcd_touch`, `esp_lcd_touch_cst9220` | 1.0.2, 2.2.0, 1.2.1, 0.1.2 | Apache-2.0 |
| `espressif/esp_tinyusb`, `usb`, `usb_host_uac`, `mdns` | 2.4.0, 1.7.0, 1.5.1, 1.12.0 | Apache-2.0 |
| `espressif/button`, `knob`, `i2c_bus`, `cmake_utilities`, `bq27220` | 4.2.3, 1.1.0, 1.5.2, 0.5.3, 0.2.0 | Apache-2.0 |
| `espressif/esp_mmap_assets`, `esp_lv_decoder`, `esp_lv_fs`, `esp_lvgl_adapter` | 2.0.1, 0.5.1, 1.0.1, 0.6.2 | Apache-2.0 |
| `espressif/spi_nand_flash` | 1.4.4 | Apache-2.0 |
| `espressif/esp_board_manager`, `esp_boards`, `esp_codec_dev` | 0.7.6, 0.7.3, 2.0.0-rc2 | Espressif Modified MIT: **only for use with Espressif's products** |
| `espressif/esp_new_jpeg` | 1.0.2 | Espressif MIT: **only for use on Espressif's products** |
| `espressif/tinyusb` | 0.21.0 | MIT |
| `lvgl/lvgl` | 9.5.0 | MIT |
| `joltwallet/littlefs` | 1.23.0 | MIT for the port; littlefs itself is BSD-3-Clause |
| `espressif/dhara` | 1.1.0 | ISC |
| `espressif/qoi` | 0.20260529.0 | MIT |
| `espressif2022/bmi270`, `espressif/bmi270_sensor`, `bmm150` | 1.1.0, 0.4.2, 1.1.0 | BSD-3-Clause, Bosch Sensortec |
| `espressif/freetype` | 2.15.0 | FreeType Licence or GPL-2.0 |
| `espressif/libpng`, `zlib` | 1.6.59, 1.4.0 | libpng-2.0, zlib |

Some of these are pulled in by others and end up unused in the app. They are listed because the build fetches them.

**The Mosaico host tools have no licence of their own yet.** `mosaico.py` and the tools behind it are in [esp-mosaico-utils](https://github.com/esp-mosaico/esp-mosaico-utils), whose `LICENSES.md` says that a licence still has to be chosen. So none of that code is here: you install it from Espressif, and this project calls it.
