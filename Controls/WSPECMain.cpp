#include <Arduino.h>
#include <VescUart.h>
#include "Sensor_Fusion.h"
#include "WSPECController.hpp"

// =========================================================================
// 1. HARDWARE PIN & MOTOR CONFIGURATION
// =========================================================================
// VESC 1 (ESP32 UART2)
#define VESC1_RX 16
#define VESC1_TX 17

// VESC 2 (ESP32 UART1)
#define VESC2_RX 18
#define VESC2_TX 19

// Fail-safe mechanical brake MOSFET/relay pin
#define BRAKE_PIN 25

// REV NEO 1.1 Motor & Drivetrain Specs
const int MOTOR_POLE_PAIRS = 7;          // 14 poles = 7 pole pairs
const double GEAR_RATIO = 3.0;
const double NEO_KT = 0.0202;            // Nm/A (derived from ~473 Kv; verify under load)
const double MOTOR_DIRECTION = -1.0;     // Set to -1.0 if negative VESC current climbs UPWARD
const double MAX_CURRENT_PER_MOTOR = 25.0; // Amps safety clamp per VESC

// Sensor Noise Variances (R values for Kalman Filter)
const double R_ENC_NORMAL = 0.01;        // (m/s)^2
const double R_MOUSE_NORMAL = 0.05;      // (m/s)^2
const uint8_t MIN_MOUSE_SQUAL = 30;      // Minimum optical surface quality

// Control Loop Timing (100 Hz = 10 ms)
const uint32_t LOOP_PERIOD_US = 10000;


VescUart VESC1;
VescUart VESC2;

RobotParams robot_params;
WSPECController controller(robot_params);
SensorFusion1D kf(10.0, 0.0); // Initial depth (m), initial velocity (m/s)

uint64_t last_loop_us = 0;

// =========================================================================
// 3. SENSOR & HARDWARE INTERFACE STUBS (Fill with your driver reads)
// =========================================================================
struct SensorReadings {
    double v_enc1;       // m/s (+ downward)
    double v_enc2;       // m/s (+ downward)
    double v_mouse1;     // m/s (+ downward)
    uint8_t squal1;      // Optical mouse 1 surface quality
    double v_mouse2;     // m/s (+ downward)
    uint8_t squal2;      // Optical mouse 2 surface quality
    double tension_n;    // Tether tension in Newtons
};

SensorReadings readSensors(double dt) {
    SensorReadings s{};
    // TODO: Replace with your actual encoder delta-count -> m/s math
    // Example: s.v_enc1 = (delta_ticks_1 / TICKS_PER_METER) / dt;
    s.v_enc1 = 0.0;
    s.v_enc2 = 0.0;

    // TODO: Replace with your optical mouse SPI/UART reads
    // Use mouse_counts_to_velocity(dx, cpi, dt) from Sensor_Fusion.h
    s.v_mouse1 = 0.0;
    s.squal1 = 0;
    s.v_mouse2 = 0.0;
    s.squal2 = 0;

    // TODO: Read load cell ADC / HX711 and convert to Newtons
    s.tension_n = 0.0; 

    return s;
}

double torqueToPerMotorCurrent(double total_torque_nm) {
    // Divide total required roller torque equally between the 2 motors
    double torque_per_motor = 0.5 * total_torque_nm;
    double amps = torque_per_motor / (NEO_KT * GEAR_RATIO);
    amps *= MOTOR_DIRECTION;
    return std::max(-MAX_CURRENT_PER_MOTOR, std::min(amps, MAX_CURRENT_PER_MOTOR));
}

// =========================================================================
// 4. SETUP & MAIN REAL-TIME LOOP
// =========================================================================
void setup() {
    Serial.begin(115200);

    // Initialize Brake Pin in locked state (LOW = unpowered/engaged)
    pinMode(BRAKE_PIN, OUTPUT);
    digitalWrite(BRAKE_PIN, LOW);

    // Initialize VESC UARTs
    Serial2.begin(115200, SERIAL_8N1, VESC1_RX, VESC1_TX);
    VESC1.setSerialPort(&Serial2);

    Serial1.begin(115200, SERIAL_8N1, VESC2_RX, VESC2_TX);
    VESC2.setSerialPort(&Serial1);

    // Configure target depth or custom RobotParams here if needed
    // ex robot_params.x_target = 5.0;
    // controller = WSPECController(robot_params);
    controller.reset();

    Serial.println("WSPEC Integrated Robot Controller Initialized.");
    last_loop_us = micros();
}

void loop() {
    uint64_t now_us = micros();
    if (now_us - last_loop_us < LOOP_PERIOD_US) {
        return; // Non-blocking wait until next 10 ms tick
    }

    double dt = (now_us - last_loop_us) / 1000000.0;
    last_loop_us = now_us;

    SensorReadings sensors = readSensors(dt);

    kf.predict(dt);
    kf.update_velocity(sensors.v_enc1, R_ENC_NORMAL);
    kf.update_velocity(sensors.v_enc2, R_ENC_NORMAL);

    if (sensors.squal1 > MIN_MOUSE_SQUAL) {
        kf.update_velocity(sensors.v_mouse1, R_MOUSE_NORMAL);
    }
    if (sensors.squal2 > MIN_MOUSE_SQUAL) {
        kf.update_velocity(sensors.v_mouse2, R_MOUSE_NORMAL);
    }

    double x_depth = kf.get_position();
    double v_down  = kf.get_velocity();
    double l_tether = x_depth; // Active tether length below top anchor


   ControlCommand cmd = controller.step(
    dt,
    x_depth,
    v_down,
    l_tether
);

    digitalWrite(BRAKE_PIN, cmd.brake_release ? HIGH : LOW);

    if (cmd.state == ControlState::HOLD) {
        // Unpowered motor while mechanical brake holds load
        VESC1.setCurrent(0.0f);
        VESC2.setCurrent(0.0f);
    } else if (cmd.state == ControlState::SOFT_START) {
        // Force-ramped, speed-capped soft-start engagement
        // (WSPECController already caps cmd.motor_torque_nm to current_f_limit)
        float current_cmd = static_cast<float>(torqueToPerMotorCurrent(cmd.motor_torque_nm));
        VESC1.setCurrent(current_cmd);
        VESC2.setCurrent(current_cmd);
    } else {
        // PRE_TORQUE & CLIMB: Full torque/current control
        float current_cmd = static_cast<float>(torqueToPerMotorCurrent(cmd.motor_torque_nm));
        VESC1.setCurrent(current_cmd);
        VESC2.setCurrent(current_cmd);
    }

    static uint8_t log_divider = 0;
    if (++log_divider >= 10) {
        log_divider = 0;
        // Note: getVescValues() blocks waiting for UART reply; poll one VESC per cycle
        // or disable during high-speed climbs if loop jitter occurs.
        Serial.printf("State:%d | Ramp:%.0f%% | Depth:%.3fm | Vel:%.3fm/s | F_cmd:%.1fN\n",
              static_cast<int>(cmd.state),
              cmd.soft_start_progress * 100.0,
              x_depth,
              v_down,
              cmd.motor_force_n);
    }
}