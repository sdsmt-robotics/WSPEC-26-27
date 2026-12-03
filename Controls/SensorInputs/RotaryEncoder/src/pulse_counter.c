#include "pulse_counter.h"

#include <string.h>

#include "esp_attr.h"

static void IRAM_ATTR pulse_isr(void *arg)
{
    pulse_counter_t *dec = (pulse_counter_t *)arg;

    portENTER_CRITICAL_ISR(&dec->lock);
    dec->pulses++;
    portEXIT_CRITICAL_ISR(&dec->lock);
}

esp_err_t pulse_counter_init(pulse_counter_t *dec, gpio_num_t pin_a,
                             bool enable_pullups)
{
    if (dec == NULL || !GPIO_IS_VALID_GPIO(pin_a)) {
        return ESP_ERR_INVALID_ARG;
    }

    memset((void *)dec, 0, sizeof(*dec));
    dec->pin_a = pin_a;
    portMUX_INITIALIZE(&dec->lock);

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << pin_a),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = enable_pullups ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        return err;
    }

    /* Arduino's attachInterrupt() may already have installed the service. */
    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    return gpio_isr_handler_add(pin_a, pulse_isr, dec);
}

void pulse_counter_deinit(pulse_counter_t *dec)
{
    gpio_isr_handler_remove(dec->pin_a);
}

pulse_counter_snapshot_t pulse_counter_read(pulse_counter_t *dec)
{
    pulse_counter_snapshot_t snap;
    portENTER_CRITICAL(&dec->lock);
    snap.pulses = dec->pulses;
    portEXIT_CRITICAL(&dec->lock);
    return snap;
}

void pulse_counter_reset(pulse_counter_t *dec)
{
    portENTER_CRITICAL(&dec->lock);
    dec->pulses = 0;
    portEXIT_CRITICAL(&dec->lock);
}
