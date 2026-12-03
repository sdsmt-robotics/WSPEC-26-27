// Reads the YUMO E6A2-CS3E wheel encoder and prints distance over Serial.
//
// Wiring (E6A2 colour code, check against the label on your encoder):
//   Brown  -> +5 V (encoder supply is 5-12 V)
//   Blue   -> GND (shared with the ESP32-S3)
//   Black  -> Phase A -> ENCODER_PIN_A
// Only a single channel is used (200 pulses/rev), so direction is not sensed.
// The output is open collector, so it only ever pulls the line low and
// it is safe to pull it up to the ESP32's 3.3 V. Do NOT pull it up to 5 V.
//
// Serial commands: send 'r' to reset the counter.

#include <Arduino.h>

#include "Encoder.h"

static constexpr gpio_num_t ENCODER_PIN_A = GPIO_NUM_4;

static constexpr uint32_t PRINT_PERIOD_MS = 100;

// Set to false once the encoder is confirmed working to print only distance.
static constexpr bool DEBUG_OUTPUT = true;

static Encoder::Config makeEncoderConfig() {
    Encoder::Config config;
    config.pinA = ENCODER_PIN_A;
    return config;
}

static Encoder wheelEncoder(makeEncoderConfig());

// Total distance traveled in meters, refreshed every loop.
static double totalDistanceM = 0.0;

// Average speed over the last full second in m/s, refreshed once per second.
// Always >= 0 because a single channel cannot sense direction.
// Not static so other files can read it with: extern double velocityMps;
double velocityMps = 0.0;

void setup() {
    Serial.begin(115200);
    delay(500);

    if (!wheelEncoder.begin()) {
        Serial.println("Encoder init failed, check the pin number");
        while (true) {
            delay(1000);
        }
    }

    Serial.printf("E6A2-CS3E: %u counts/rev, wheel %.4f m, %.6f m/count\n",
                  (unsigned)kEncoderCountsPerRev, kWheelDiameterM,
                  wheelEncoder.metersPerCount());
}

void loop() {
    static uint32_t lastPrintMs = 0;

    if (Serial.available() > 0 && Serial.read() == 'r') {
        wheelEncoder.reset();
        Serial.println("Encoder reset");
    }

    wheelEncoder.update();
    totalDistanceM = wheelEncoder.totalDistanceMeters();
    velocityMps = wheelEncoder.velocityMps();

    uint32_t now = millis();
    if (now - lastPrintMs >= PRINT_PERIOD_MS) {
        lastPrintMs = now;
        if (DEBUG_OUTPUT) {
            // A is the raw pin level; it should flip between 0 and 1
            // as the shaft is turned slowly by hand.
            Serial.printf("Distance: %.3f m  Velocity: %.3f m/s  A=%d  counts=%lu\n",
                          totalDistanceM, velocityMps,
                          gpio_get_level(ENCODER_PIN_A),
                          (unsigned long)wheelEncoder.counts());
        } else {
            Serial.printf("Distance: %.3f m  Velocity: %.3f m/s\n",
                          totalDistanceM, velocityMps);
        }
    }
}
