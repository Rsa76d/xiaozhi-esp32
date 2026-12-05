# Robik — XiaoZhi on ESP32-S3 (Rsa76d build)

Fork branch `rsa-robik`, based on upstream `78/xiaozhi-esp32` @ `71add18`.

## Hardware

| Part | Pins (ESP32-S3 N16R8) |
|---|---|
| ICS-43434 mic (L/R → GND, 3.3 V) | WS 4, SCK 5, SD 6 |
| MAX98357A amp | DIN 7, BCLK 15, LRC 16 |
| ST7735S 128×160 (used landscape 160×128, VCC 5 V with J1 open) | MOSI 47, CLK 21, DC 40, RST 45, CS 41, BL 42 |
| WS2812 RGB LED | 48 |
| BOOT button | 0 |

## What this build changes

- Landscape ST7735 160×128 (`config.h`), 64 px emoji (`main/CMakeLists.txt`).
- Status bar: Wi-Fi icon + `HH:MM:SS DD/MM/YYYY` (14 px font), refreshed every second.
- Meadow background, day theme 07:00–20:00, night theme otherwise (`meadow_bg.h`).
- Screen dims after 30 s idle, backlight off after 2 min, wakes on wake word / BOOT.
- Brighter RGB LED (`main/led/single_led.cc`).
- Long press BOOT (~2 s) at any time → Wi-Fi / settings portal.
- Home Assistant device over MQTT discovery (`ha_mqtt.cc`): state, volume, screen
  brightness, wake button, last user/assistant phrases. Broker settings are entered
  in the Wi-Fi portal, block "Home Assistant (MQTT)" (`portal_settings.cc`).
- Wake word: Jarvis (`wn9_jarvis_tts`), UI language uk-UA.

## Build

```
python scripts/build.py bread-compact-wifi-lcd -c config_st7735.json --language uk-UA --wake-word wn9_jarvis_tts
```

Flash without erasing NVS (keeps Wi-Fi and MQTT settings):

```
esptool --chip esp32s3 -b 460800 write-flash 0xd000 build/ota_data_initial.bin 0x20000 build/xiaozhi.bin 0x800000 build/generated_assets.bin
```

`config_st7735_robik.json` is the experimental custom wake word "Робік" (MultiNet, "luo bi ke").

## Note

This is a personal branch. Some changes touch shared code (`lvgl_display.cc` clock format,
`single_led.cc` brightness, `portal_settings.cc`, emoji size in `main/CMakeLists.txt`) and
modify the existing `bread-compact-wifi-lcd` board, so it is not intended for upstream as is.
Builds were compile-tested; hardware-tested by the owner on v11.

## Web interface (v17+)

Open `http://<speaker IP>/` (IP is shown in HA / on the router).

- Status: state, Wi-Fi, uptime, memory, live mic/speaker meters, wake button.
- Controls: volume, brightness, mic gain, LCD contrast (VCOM), gamma curve.
- Settings: day-theme hours (live), dim/off timers and wake-word sensitivity (after reboot).
- Home Assistant MQTT settings, browser OTA (app .bin), admin password, Wi-Fi portal, reboot, live log.
- Admin password (MQTT settings, OTA, password change) defaults to `robik`; change it on first use.
- NVS namespace `rsa`: `day_from`, `day_to`, `dim_s`, `off_s`, `wake_mode`, `web_pass`, `lcd_vcom`, `lcd_gamma`, `mic_gain_db`.
- Browser OTA writes the other app slot (ota_0/ota_1); the image is confirmed after the first successful server check, otherwise the bootloader rolls back.
