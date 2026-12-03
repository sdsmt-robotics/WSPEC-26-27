#include "WSPECController.hpp"

namespace {
double clampVal(double val, double low, double high) {
    return std::max(low, std::min(val, high));
}
}  // namespace

WSPECController::WSPECController(const RobotParams& params)
    : p_(params) {}

void WSPECController::reset() {
    state_ = ControlState::HOLD;
    int_err_ = 0.0;
    pre_torque_timer_ = 0.0;
    soft_start_timer_ = 0.0;
}

ControlCommand WSPECController::step(
    double dt,
    double x_depth,
    double v_down,
    double l_tether
) {
    // Guard against clock jitter
    dt = clampVal(dt, 1e-4, 0.1);

    const double l_eff = std::max(l_tether, p_.l_min);
    const double k_eff = p_.ea_stiffness / l_eff;

    const double pos_err = x_depth - p_.x_target;  // Positive when below target (need to climb up)
    const double v_up = -v_down;                   // Positive when climbing upward

    // Safety hard stop near top anchor
    if (l_tether <= p_.l_min && pos_err <= 0.0) {
        state_ = ControlState::HOLD;
    }

    // ---------------------------------------------------------------------
    // 1. STATE TRANSITION LOGIC (TENSION-FREE)
    // ---------------------------------------------------------------------
    const bool at_target =
        (std::abs(pos_err) < p_.pos_deadband) &&
        (std::abs(v_down) < p_.vel_deadband);

    switch (state_) {
        case ControlState::HOLD:
            if (!at_target) {
                state_ = ControlState::PRE_TORQUE;
                pre_torque_timer_ = 0.0;
                soft_start_timer_ = 0.0;
                int_err_ = 0.0;
            }
            break;

        case ControlState::PRE_TORQUE:
            pre_torque_timer_ += dt;
            if (pre_torque_timer_ >= p_.brake_release_time) {
                state_ = ControlState::SOFT_START;
                soft_start_timer_ = 0.0;
                int_err_ = 0.0;
            }
            break;

        case ControlState::SOFT_START:
            if (at_target) {
                state_ = ControlState::HOLD;
                int_err_ = 0.0;
            } else {
                soft_start_timer_ += dt;
                // Transition to full CLIMB once ramp finishes AND robot isn't overspeeding
                // (Overspeeding at low force indicates slack is still being reeled in)
                const bool ramp_complete = (soft_start_timer_ >= p_.soft_start_duration);
                const bool velocity_controlled = (std::abs(v_up) <= (p_.v_soft_start * 1.25));

                if (ramp_complete && velocity_controlled) {
                    state_ = ControlState::CLIMB;
                }
            }
            break;

        case ControlState::CLIMB:
            if (at_target) {
                state_ = ControlState::HOLD;
                int_err_ = 0.0;
            }
            break;
    }

    // ---------------------------------------------------------------------
    // 2. STATE OUTPUT & CASCADED CONTROL COMPUTATION
    // ---------------------------------------------------------------------
    const double f_limit = std::min(p_.f_max, 0.85 * p_.f_slip_max());
    const double weight_n = p_.mass * p_.gravity;

    bool brake_release = false;
    double f_motor = 0.0;
    double v_wheel_cmd = 0.0;
    double ramp_alpha = 0.0;

    switch (state_) {
        case ControlState::HOLD:
            brake_release = false;  // Unpowered = mechanically locked
            f_motor = 0.0;
            v_wheel_cmd = 0.0;
            int_err_ = 0.0;
            ramp_alpha = 0.0;
            break;

        case ControlState::PRE_TORQUE:
            // Energize brake coil while pre-loading motor with safe partial weight
            brake_release = true;
            f_motor = std::min(f_limit, p_.pre_torque_ratio * weight_n);
            v_wheel_cmd = 0.0;
            ramp_alpha = 0.0;
            break;

        case ControlState::SOFT_START:
        case ControlState::CLIMB: {
            brake_release = true;

            // Compute ramp factor: 0.0 -> 1.0 during SOFT_START, 1.0 during CLIMB
            if (state_ == ControlState::SOFT_START) {
                ramp_alpha = clampVal(soft_start_timer_ / p_.soft_start_duration, 0.0, 1.0);
            } else {
                ramp_alpha = 1.0;
            }

            // Cap maximum commanded speed during SOFT_START to protect slack Kevlar
            const double current_v_max = (state_ == ControlState::SOFT_START)
                ? p_.v_soft_start
                : p_.v_climb_max;

            // Outer Loop: Position P-control -> Desired upward velocity
            const double v_des = clampVal(
                p_.kp_pos * pos_err,
                -current_v_max,
                current_v_max
            );

            // Ramp the allowable motor force ceiling from gentle slack takeup to full f_limit
            const double f_soft_min = std::min(f_limit, p_.soft_start_min_ratio * weight_n);
            const double current_f_limit = f_soft_min + ramp_alpha * (f_limit - f_soft_min);

            // Scale gravity feedforward smoothly during soft-start so slack doesn't launch the robot
            const double f_ff = ramp_alpha * weight_n;

            // Gain Scheduling: Scale gains down as tether shortens & stiffens
            const double stiffness_scale = std::min(1.0, l_eff / p_.l_ref);
            const double kp_v = p_.kp_vel_base * std::sqrt(stiffness_scale);
            const double ki_v = p_.ki_vel_base * stiffness_scale;

            // Inner Loop: Velocity PI + Ramped Gravity Feedforward + Active Bounce Damping
            const double vel_err = v_des - v_up;
            const double f_damp = -p_.kd_tension * k_eff * v_up;

            const double f_unsat = f_ff + (kp_v * vel_err) + (ki_v * int_err_) + f_damp;
            f_motor = clampVal(f_unsat, 0.0, current_f_limit);

            // Conditional Integration (Anti-Windup)
            if ((f_motor == f_unsat) || (vel_err * int_err_ < 0.0)) {
                int_err_ += vel_err * dt;
            }

            v_wheel_cmd = v_des;
            break;
        }
    }

    ControlCommand cmd{};
    cmd.state = state_;
    cmd.brake_release = brake_release;
    cmd.motor_force_n = f_motor;
    cmd.motor_torque_nm = f_motor * p_.roller_radius;
    cmd.target_wheel_rad_s = v_wheel_cmd / p_.roller_radius;
    cmd.soft_start_progress = ramp_alpha;
    return cmd;
}