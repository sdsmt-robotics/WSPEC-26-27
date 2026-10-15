#include <Arduino.h>
#include "pins.h"
#include "joystick.h"
#include "lcd.h"

void setup() {
    // put your setup code here, to run once:
    pinMode(DI_ENABLE,INPUT);
    pinMode(DI_ESTOP,INPUT_PULLUP);
    pinMode(AI_VJOYSTICK1,INPUT);
    pinMode(AI_HJOYSTICK1,INPUT);
    pinMode(DO_ENABLE,OUTPUT);
    analogReadResolution(10);
    Serial.begin(9600);
    //Wire.setPins(I2C_SDA_16X2,I2C_SCL_16X2);
    //setup_lcd();
}

void loop() {
    // put your main code here, to run repeatedly:
    if(digitalRead(DI_ENABLE)) {
        // Transmit to enable bot over ESPNow
        digitalWrite(DO_ENABLE,1);

    } else {
        // Transmit to disable the bot (gracefully) over ESPNow
        digitalWrite(DO_ENABLE,0);
    }

    // if(!digitalRead(DI_ESTOP)) {
        // Transmit to disable the bot (immediately)
    // }

    // digitalWrite(DO_ENABLE,enableRecieved) // Over ESPNow
    // State operation = TransmitRecieveWithBackup(State::STOP) // Over ESPNow

    JoystickOutput current = readJoystick(AI_HJOYSTICK1,AI_VJOYSTICK1);
    // Serial.println(String(current.x,2) + "," + String(current.y,2));
    // Testing to make sure it works
    
    //update_joystick(current);
    //update_moving(operation);
}

