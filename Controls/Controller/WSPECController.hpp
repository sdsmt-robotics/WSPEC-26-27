#pragma once

#include <algorithm>
#include <cmath>

enum class ControlState {
    HOLD,        // Negative brake engaged, motor unpowered
    PRE_TORQUE,  // Building moderate holding torque while brake coil releases
    SOFT_START,  // Speed-limited, force-ramped engagement (replaces SLACK_TAKEUP)
    CLIMB        // Full cascaded Pos/Vel control with gain scheduling
};

struct RobotParams {
    // Physical & Tether Properties (8 kg robot, 110 m Aramid/Kevlar tether)
    double mass = 8.0;                  // kg
    double gravity = 9.81;              // m/s^2
    double ea_stiffness = 150000.0;     // N (Aramid/Kevlar axial stiffness)
    double f_max = 160.0;               // N (Max actuator force)
    double mu_roller = 0.7;             // Rubber-on-Kevlar friction coeff
    double n_clamp = 390.0;             // N (Pinch roller clamping force)
    double roller_radius = 0.025;       // m (25 mm drive roller radius)

    // Mission & Safety Limits
    double x_target = 109.0;             // m (Target depth from top anchor)
    double l_ref = 110.0;               // m (Reference tether length)
    double l_min = 1.0;                 // m (Hard stop distance below anchor)
    double pos_deadband = 0.015;        // m (1.5 cm deadband to engage brake)
    double vel_deadband = 0.02;         // m/s (Max speed to engage brake)

    // Speed & Tension-Free Soft-Start Thresholds
    double v_soft_start = 0.30;         // m/s (Max speed during soft-start engagement)
    double v_climb_max = 1;           // m/s (Max nominal climb speed) actual is 6, 1 is for testing
    double brake_release_time = 0.04;   // s (40 ms mechanical brake release delay)
    double pre_torque_ratio = 0.60;     // Fraction of m*g applied during brake release
    double soft_start_min_ratio = 0.25; // Starting force fraction of m*g (gentle on slack)
    double soft_start_duration = 0.40;  // s (Ramp time from soft_start_min to f_limit)

    // Cascaded Controller Gains
    double kp_pos = 1.2;                // 1/s (Outer loop position gain)
    double kp_vel_base = 80.0;          // N*s/m (Inner loop base velocity P-gain)
    double ki_vel_base = 40.0;          // N/m (Inner loop base velocity I-gain)
    double kd_tension = 0.04;           // s (Active bounce damping)

    double f_slip_max() const {
        return mu_roller * n_clamp;     // 273.0 N
    }
};

struct ControlCommand {
    ControlState state;
    bool brake_release;
    double motor_force_n;
    double motor_torque_nm;
    double target_wheel_rad_s;
    double soft_start_progress; // 0.0 to 1.0 (useful for telemetry debugging)
};

class WSPECController {
public:
    explicit WSPECController(const RobotParams& params);

    // Tension input removed for tension-free soft-start operation
    ControlCommand step(
        double dt,
        double x_depth,
        double v_down,
        double l_tether
    );

    void reset();
    ControlState currentState() const { return state_; }

private:
    RobotParams p_;
    ControlState state_ = ControlState::HOLD;
    double int_err_ = 0.0;
    double pre_torque_timer_ = 0.0;
    double soft_start_timer_ = 0.0;
};