# ESP32 Controller

## How to build
1. Download PlatformIO
2. Open PlatformIO
3. Pick Folder ('Joystick')
4. Ctrl+P ('>PlatformIO: Build') or Ctrl+Alt+B

## How to upload
5. All prev steps
6. Ctrl+P ('>PlatformIO: Upload') or Ctrl+Alt+U

## Dependencies:
* Ardiuno (from PlatformIO)
* ESP32 Board Library
* LiquidCrystal_AIP31068 
    * Wire Library

## Ability:
* Read from (2?) Joystick
* Read enable switch and estop button
* Output enable to led
* Output to LCD over I2C