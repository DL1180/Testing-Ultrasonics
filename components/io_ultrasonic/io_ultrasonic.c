#include "io_ultrasonic.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include <stddef.h>

// Direct GPIO, in DIST column order: D10/D9, D3/D4, D5/D8.
// ECHO inputs must be reduced from 5 V to 3.3 V before the ESP32.
static const gpio_num_t trig[] = {GPIO_NUM_9, GPIO_NUM_4, GPIO_NUM_6};
static const gpio_num_t echo[] = {GPIO_NUM_8, GPIO_NUM_5, GPIO_NUM_7};
_Static_assert(sizeof(trig)/sizeof(trig[0]) == ULTRASONIC_SENSOR_COUNT, "TRIG count mismatch");
_Static_assert(sizeof(echo)/sizeof(echo[0]) == ULTRASONIC_SENSOR_COUNT, "ECHO count mismatch");
static ultrasonic_reading_t readings[ULTRASONIC_SENSOR_COUNT];
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static unsigned count, active, next;
static bool ready, waiting;
static int64_t deadline, next_trigger;
static volatile bool armed, risen, complete;
static volatile int64_t rise, fall;

// ECHO transitions are timestamped in an interrupt; the main loop never
// blocks waiting for an ECHO pulse.
static void echo_edge(void *arg)
{
    unsigned i = (unsigned)(uintptr_t)arg;
    int level = gpio_get_level(echo[i]);
    int64_t now = esp_timer_get_time();
    portENTER_CRITICAL_ISR(&lock);
    if (armed && i == active) {
        if (level && !risen) {
            rise = now;
            risen = true;
        } else if (!level && risen) {
            fall = now;
            complete = true;
            armed = false;
        }
    }
    portEXIT_CRITICAL_ISR(&lock);
}

esp_err_t io_ultrasonic_init(unsigned n)
{
    if (n < 1 || n > ULTRASONIC_SENSOR_COUNT || ready)
        return ESP_ERR_INVALID_ARG;
    count = n;
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK) return err;
    for (unsigned i = 0; i < count; ++i) {
        const gpio_config_t t = {
            .pin_bit_mask = 1ULL << trig[i], .mode = GPIO_MODE_OUTPUT
        };
        const gpio_config_t e = {
            .pin_bit_mask = 1ULL << echo[i], .mode = GPIO_MODE_INPUT,
            .intr_type = GPIO_INTR_ANYEDGE
        };
        if ((err = gpio_config(&t)) != ESP_OK ||
            (err = gpio_set_level(trig[i], 0)) != ESP_OK ||
            (err = gpio_config(&e)) != ESP_OK ||
            (err = gpio_isr_handler_add(echo[i], echo_edge,
                                       (void *)(uintptr_t)i)) != ESP_OK ||
            (err = gpio_intr_disable(echo[i])) != ESP_OK)
            return err;
    }
    ready = true;
    return ESP_OK;
}

static void fail(void)
{
    portENTER_CRITICAL(&lock);
    armed = false;
    portEXIT_CRITICAL(&lock);
    for (unsigned i = 0; i < count; ++i) {
        (void)gpio_intr_disable(echo[i]);
        (void)gpio_set_level(trig[i], 0);
        readings[i].valid = false;
    }
    waiting = ready = false;
}

void io_ultrasonic_update(void)
{
    if (!ready) return;
    int64_t now = esp_timer_get_time();
    if (waiting) {
        portENTER_CRITICAL(&lock);
        bool done = complete;
        int64_t r = rise, f = fall;
        if (done || now >= deadline) armed = false;
        portEXIT_CRITICAL(&lock);
        if (!done && now < deadline) return;
        if (gpio_intr_disable(echo[active]) != ESP_OK) {
            fail();
            return;
        }
        readings[active].valid = false;
        float d = (f - r) * 0.0001715f;
        if (done && f > r && f <= deadline &&
            d >= ULTRASONIC_MIN_DISTANCE_M && d <= ULTRASONIC_MAX_DISTANCE_M)
            readings[active] = (ultrasonic_reading_t){d, true, f};
        waiting = false;
    }
    if (now < next_trigger) return;
    unsigned i = next;
    next = (next + 1) % count;
    next_trigger = now + 65000;
    if (gpio_get_level(echo[i])) {
        readings[i].valid = false;
        return;
    }
    portENTER_CRITICAL(&lock);
    active = i;
    risen = complete = false;
    rise = fall = 0;
    armed = true;
    portEXIT_CRITICAL(&lock);
    if (gpio_intr_enable(echo[i]) != ESP_OK ||
        gpio_set_level(trig[i], 1) != ESP_OK) {
        fail();
        return;
    }
    esp_rom_delay_us(10);
    if (gpio_set_level(trig[i], 0) != ESP_OK) {
        fail();
        return;
    }
    now = esp_timer_get_time();
    deadline = now + 30000;
    next_trigger = now + 65000;
    waiting = true;
}

bool io_ultrasonic_get(unsigned i, ultrasonic_reading_t *out)
{
    if (!out || i >= count) return false;
    *out = readings[i];
    if (!ready || esp_timer_get_time() - out->measured_us >= 1000000)
        out->valid = false;
    return true;
}
bool io_ultrasonic_is_ready(void) { return ready; }
