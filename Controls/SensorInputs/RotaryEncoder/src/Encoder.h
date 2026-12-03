// Wheel encoder: turns single-channel pulses from the YUMO E6A2-CS3E into meters.
#pragma once

#include <stdint.h>

#include "pulse_counter.h"

// YUMO E6A2-CS3E: 200 pulses per revolution on channel A.
constexpr uint32_t kEncoderPulsesPerRev = 200;
// Only the rising edge of channel A is counted, so one count per pulse.
constexpr uint32_t kEncoderCountsPerRev = kEncoderPulsesPerRev;
// 2 3/8 in diameter wheel.
constexpr double kInchesToMeters = 0.0254;
constexpr double kWheelDiameterIn = 2.375;
constexpr double kWheelDiameterM = kWheelDiameterIn * kInchesToMeters;

class Encoder {
public:
    struct Config {
        gpio_num_t pinA = GPIO_NUM_NC;
        uint32_t countsPerRev = kEncoderCountsPerRev;
        double wheelDiameterM = kWheelDiameterM;
        bool internalPullups = true;
        // Window that velocityMps() is averaged over.
        uint32_t velocityPeriodMs = 1000;
    };

    explicit Encoder(const Config &config);
    ~Encoder();

    Encoder(const Encoder &) = delete;
    Encoder &operator=(const Encoder &) = delete;

    // Starts counting. Returns false if the pin could not be configured.
    bool begin();

    // Zeros the count.
    void reset();

    // Pulses counted since begin()/reset(). A single channel cannot tell
    // direction, so this only ever increases.
    uint32_t counts() const;

    // Wheel revolutions since begin()/reset().
    double revolutions() const;

    // Total distance traveled in meters since begin()/reset().
    double totalDistanceMeters() const;

    // Call often (e.g. every loop()). Once per velocity period it recalculates
    // velocityMps() from the pulses counted during that period.
    void update();

    // Average speed in m/s over the last full velocity period (1 s by
    // default). Always >= 0 because a single channel cannot sense direction.
    double velocityMps() const { return velocityMps_; }

    double metersPerCount() const { return metersPerCount_; }

private:
    Config config_;
    double metersPerCount_;
    mutable pulse_counter_t counter_;
    bool started_ = false;

    int64_t velocityWindowStartUs_ = 0;
    uint32_t velocityWindowStartCounts_ = 0;
    double velocityMps_ = 0.0;
};
