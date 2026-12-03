/*
 * Interrupt-driven single-channel pulse counter for the ESP32-S3 (plain C).
 *
 * Only channel A is used. Every rising edge on A is counted, so a
 * 200 pulse/rev encoder produces 200 counts/rev. With a single channel the
 * direction of rotation cannot be detected, so the count only ever increases.
 */
#ifndef PULSE_COUNTER_H
#define PULSE_COUNTER_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    gpio_num_t pin_a;

    volatile uint32_t pulses;   /* rising edges seen on channel A */

    portMUX_TYPE lock;
} pulse_counter_t;

typedef struct {
    uint32_t pulses;
} pulse_counter_snapshot_t;

/*
 * Configures pin A as an input with a rising-edge interrupt and starts
 * counting. The E6A2-CS3E has open-collector outputs, so the line needs a
 * pull-up to 3.3 V. The internal pull-up (~45 kOhm) works at low speed; use an
 * external 2.2-4.7 kOhm pull-up for clean edges and set enable_pullups to false.
 */
esp_err_t pulse_counter_init(pulse_counter_t *dec, gpio_num_t pin_a,
                             bool enable_pullups);

/* Detaches the interrupt. Counts are left as they were. */
void pulse_counter_deinit(pulse_counter_t *dec);

/* Reads the counter. */
pulse_counter_snapshot_t pulse_counter_read(pulse_counter_t *dec);

/* Zeros the counter. */
void pulse_counter_reset(pulse_counter_t *dec);

#ifdef __cplusplus
}
#endif

#endif /* PULSE_COUNTER_H */
