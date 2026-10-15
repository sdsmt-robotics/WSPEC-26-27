#include <Arduino.h>
#include "joystick.h"

JoystickOutput readJoystick(int pinX, int pinY) {
    const uint16_t resolution = 0b1111111111;

    // In range [0 - resolution]

    uint16_t readX = analogRead(pinX);
    uint16_t readY = analogRead(pinY);

    // In range [0.0f - 1.0f]

    float normalizedX = float(readX) / float(resolution);
    float normalizedY = float(readY) / float(resolution);

    // In range [-1.0f - 1.0f]

    float coordinateX = -((normalizedX * 2.0f) - 1.0f);
    float coordinateY = -((normalizedY * 2.0f) - 1.0f);

    JoystickOutput jo;
    jo.x = coordinateX;
    jo.y = coordinateY;
    
    return jo;
}