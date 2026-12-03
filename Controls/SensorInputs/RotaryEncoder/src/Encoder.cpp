#include "Encoder.h"

#include <math.h>

#include "esp_timer.h"

Encoder::Encoder(const Config &config)
    : config_(config),
      metersPerCount_(M_PI * config.wheelDiameterM / config.countsPerRev),
      counter_() {}

Encoder::~Encoder() {
    if (started_) {
        pulse_counter_deinit(&counter_);
    }
}

bool Encoder::begin() {
    if (started_) {
        return true;
    }
    esp_err_t err = pulse_counter_init(&counter_, config_.pinA,
                                       config_.internalPullups);
    started_ = (err == ESP_OK);
    if (started_) {
        velocityWindowStartUs_ = esp_timer_get_time();
        velocityWindowStartCounts_ = counts();
    }
    return started_;
}

void Encoder::reset() {
    pulse_counter_reset(&counter_);
    velocityWindowStartUs_ = esp_timer_get_time();
    velocityWindowStartCounts_ = 0;
    velocityMps_ = 0.0;
}

void Encoder::update() {
    if (!started_) {
        return;
    }
    int64_t nowUs = esp_timer_get_time();
    int64_t elapsedUs = nowUs - velocityWindowStartUs_;
    if (elapsedUs < static_cast<int64_t>(config_.velocityPeriodMs) * 1000) {
        return;
    }
    // Divides by the actual elapsed time so a late call doesn't skew the result.
    uint32_t nowCounts = counts();
    uint32_t deltaCounts = nowCounts - velocityWindowStartCounts_;
    velocityMps_ = deltaCounts * metersPerCount_ / (elapsedUs / 1e6);
    velocityWindowStartUs_ = nowUs;
    velocityWindowStartCounts_ = nowCounts;
}

uint32_t Encoder::counts() const {
    return pulse_counter_read(&counter_).pulses;
}

double Encoder::revolutions() const {
    return static_cast<double>(counts()) / config_.countsPerRev;
}

double Encoder::totalDistanceMeters() const {
    return counts() * metersPerCount_;
}
