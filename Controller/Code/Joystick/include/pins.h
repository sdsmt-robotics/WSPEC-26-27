#pragma once
#ifndef PINS_H
#define PINS_H

// --------------------------------------------------
//                  INPUT PINS
// --------------------------------------------------

/*
    ENABLE

    Description:
    Enables the robot when switch is high

    Type: Digitial
    Pull Behavior: None

*/
constexpr int DI_ENABLE = 1;

/*
    ESTOP

    Description:
    Sends emergency stop command to robot when low

    Type: Digitial
    Pull Behavior: Up

*/
constexpr int DI_ESTOP = 2;

/*
    VJOYSTICK1

    Description:
    Provides vertical component for joystick 1

    Type: Analog

*/
constexpr int AI_VJOYSTICK1 = 4;

/*
    HJOYSTICK1

    Description:
    Provides horizontal component for joystick 1

    Type: Analog

*/
constexpr int AI_HJOYSTICK1 = 5;

// --------------------------------------------------
//                  OUTPUT PINS
// --------------------------------------------------

/*
    ENABLE

    Description:
    Lights the led when robot is enabled

    Type: Digitial
    Pull Behavior: None

*/
constexpr int DO_ENABLE = 3;

// --------------------------------------------------
//                  PROTOCOL
// --------------------------------------------------

/*
    16X2

    Description:
    LCD output of the controller

    Protocol: I2C
    Type: SCL
*/
constexpr int I2C_SCL_16X2 = 7;

/*
    16X2

    Description:
    LCD output of the controller

    Protocol: I2C
    Type: SDA
*/
constexpr int I2C_SDA_16X2 = 6;

#endif