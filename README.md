# Bad Apple on ESP32-S3

Plays the Bad Apple!! video on an ESP32-S3 handheld with a 1.8" ST7735 screen (160x128). Built with ESP-IDF using the `esp_lcd` driver. The video frames are stored in a dedicated flash partition and streamed to the screen.

## Hardware

- ESP32-S3 N16R8 (16 MB flash)
- 1.8" ST7735 screen, 160x128

| Screen pin | GPIO |
|------------|------|
| CS | 9 |
| RESET | 14 |
| A0/DC | 10 |
| SDA/MOSI | 11 |
| SCK | 12 |
| VCC, LED | 3V3 |

## How it works

1. `ffmpeg` converts the video into a raw `frames.bin` file (about 8.3 MB).
2. `partitions.csv` defines a data partition for the frames.
3. The firmware reads the frames from that partition and pushes them to the screen.

## Build and flash

Requires ESP-IDF v6.1. Change `COMx` to your port.

1. Build:

```
idf.py build
```

2. Flash the program:

```
idf.py -p COMx flash
```

3. Flash the frames to the data partition (offset `0x210000`):

```
python -m esptool --chip esp32s3 -p COM5 write_flash 0x210000 frames.bin
```

4. Open the monitor:

```
idf.py -p COMx monitor
```

## Making `frames.bin`

`frames.bin` and the video are not included in this repo. Get your own copy of `bad_apple.mp4`, put it in the project folder, then convert it to 1-bit frames, 160x120 at 15 fps:

```
ffmpeg -i bad_apple.mp4 -vf "fps=15,scale=160:120,format=monob" -f rawvideo frames.bin
```

Each frame is 2400 bytes (160 x 120 / 8), so `frames.bin` should be 8354400 bytes (3481 frames, about 232 seconds). Check the size with:

```
(Get-Item frames.bin).Length
```

## Credits

- Bad Apple!! video and music belong to their original creators.
- Built with [ESP-IDF](https://github.com/espressif/esp-idf).

## License

Add a license of your choice (for example MIT) for the code in this repo.
