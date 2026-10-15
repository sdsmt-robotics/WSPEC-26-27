#include <Arduino.h>
#include "lcd.h"

void setup_lcd() {
    lcd.init();

    lcd.createChar(0, bell);
    lcd.createChar(1, note);
    lcd.createChar(2, connection);
    lcd.createChar(3, heart);
    lcd.createChar(4, duck);
    lcd.createChar(5, check);
    lcd.createChar(6, cross);
    lcd.createChar(7, retarrow);
    
    lcd.home();

    lcd.print("Joy: (0000,0000)");
    lcd.setCursor(1,0);
    lcd.print("Moving: XXXX");
}

void update_joystick(JoystickOutput jo) {
    lcd.setCursor(0,6);
    String output = String(jo.x,2) + String(",") + String(jo.y,2);
    lcd.print(output);
}

void update_moving(State st) {
    lcd.setCursor(1,8);
    switch(st) {
        case State::DOWN:
            lcd.print("DOWN");
        break;
        case State::UP:
            lcd.print(" UP ");
        break;
        case State::STOP:
            lcd.print("STOP");
        break;
    }
}