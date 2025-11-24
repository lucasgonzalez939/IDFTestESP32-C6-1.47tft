# ESP32-C6 with Waveshare 1.47" TFT Display

This project demonstrates how to interface an ESP32-C6 microcontroller with a Waveshare 1.47" TFT display (ST7789V driver) over SPI.

## Hardware Specifications

- **Microcontroller**: ESP32-C6
- **Display**: Waveshare 1.47" TFT LCD
  - Resolution: 172x320 pixels
  - Driver IC: ST7789V
  - Interface: SPI
  - Color depth: RGB565 (16-bit)

## Pin Configuration

The default pin configuration (can be modified in `main/main.c`):

```
MOSI  -> GPIO 6
CLK   -> GPIO 7
CS    -> GPIO 14
DC    -> GPIO 15
RST   -> GPIO 21
BCKL  -> GPIO 22
```

⚠️ **Important**: Adjust these pins according to your actual wiring!

## Getting Started

### Prerequisites

1. ESP-IDF installed and configured
2. ESP-IDF extension for VS Code (already installed)
3. USB cable to connect ESP32-C6 to your computer

### Building the Project

1. Open the command palette (Ctrl+Shift+P)
2. Run: `ESP-IDF: Set Espressif Device Target` → Select `esp32c6`
3. Run: `ESP-IDF: Build your Project`

### Flashing

1. Connect your ESP32-C6 via USB
2. Run: `ESP-IDF: Select Port to Use`
3. Run: `ESP-IDF: Flash your Project`

### Monitoring

Run: `ESP-IDF: Monitor Device`

## Features

The example code includes:

- ST7789V driver initialization
- SPI communication with the display
- RGB565 color conversion
- Screen fill functions
- Color cycle demonstration

## Customization

### Changing Pin Assignments

Edit the pin definitions in `main/main.c`:

```c
#define PIN_NUM_MOSI    6
#define PIN_NUM_CLK     7
#define PIN_NUM_CS      14
#define PIN_NUM_DC      15
#define PIN_NUM_RST     21
#define PIN_NUM_BCKL    22
```

### Display Rotation

Modify the MADCTL register value in `lcd_init()`:

```c
// Memory data access control (rotation and BGR)
lcd_cmd(ST7789_MADCTL);
data[0] = 0x00; // Change this value:
                // 0x00 = normal
                // 0x60 = rotate 90°
                // 0xC0 = rotate 180°
                // 0xA0 = rotate 270°
lcd_data(data, 1);
```

## Troubleshooting

- **Display shows nothing**: Check power supply and wiring
- **Wrong colors**: Try toggling INVON/INVOFF commands
- **Shifted display**: Adjust column/row offset in `lcd_set_window()`
- **Compile errors**: Ensure ESP-IDF target is set to `esp32c6`

## Next Steps

- Add graphics library (LVGL) for advanced UI
- Implement touch support if using touchscreen variant
- Add text rendering capabilities
- Create custom graphics and animations

## Resources

- [ESP32-C6 Datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-c6_datasheet_en.pdf)
- [ST7789V Datasheet](https://www.waveshare.com/w/upload/a/ae/ST7789_Datasheet.pdf)
- [ESP-IDF Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/)
