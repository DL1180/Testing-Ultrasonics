// Alternative bench entry point, selected by PlatformIO environment partner_commands.
// This is NOT navigation firmware. Do not use with an occupied or moving chair.
#if defined(PARTNER_COMMAND_BENCH) || defined(PARTNER_BENCH_HOST_TEST)
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "comms.h"

#define BENCH_MOTION_VERIFIED 0   // Default inhibits; qualified bench approval required.
#define MAX_REQUEST_MILLI 300     // Requests outside +/- 0.300 are rejected, not clamped.
#define PARTNER_POWER_PERCENT 30   // Partner's MAX_POWER=0.30, not full driver output.
#define DRIVER_FULL_SCALE 127
#define ARM_WINDOW_US 10000000LL   // Waiting for first command (always stopped).
#define MAX_SESSION_US 1500000LL   // Absolute motion-session limit; repeats cannot extend it.
#define WATCHDOG_MS 250           // Fresh valid command deadline while moving.

typedef struct {
    bool armed, active;
    int16_t a, b;
    int16_t requested_left, requested_right;
    int64_t arm_until, session_until;
} bench_t;

typedef enum {
    QUIET, ARMED, ACCEPTED, STOPPED, REJECTED, WATCHDOG_STOP, SESSION_STOP, INTERLOCK_STOP
} result_t;

static void disarm(bench_t *s)
{
    *s = (bench_t){0};
}

static int16_t output_for(int16_t milli)
{
    int32_t magnitude = milli < 0 ? -(int32_t)milli : milli;
    // Same target scaling as roundf(normalized * 0.30f * 127), using integers.
    int16_t level = (int16_t)((magnitude * PARTNER_POWER_PERCENT * DRIVER_FULL_SCALE + 50000) / 100000);
    return milli < 0 ? -level : level;
}

// Pure state machine shared by flash build and host assertions.
// No movement before a separate ARM, no auto-rearm on any stop.
static result_t step(bench_t *s, int64_t now, bool healthy, bool sticky_stop,
                     bool timed_out, const pi_cmd_t *cmd)
{
    if (!healthy || sticky_stop) {
        bool announced = s->armed || cmd != NULL || sticky_stop;
        disarm(s);
        return announced ? (!healthy ? INTERLOCK_STOP : STOPPED) : QUIET;
    }
    if (s->active && (timed_out || now >= s->session_until)) {
        disarm(s);
        return timed_out ? WATCHDOG_STOP : SESSION_STOP;
    }
    if (s->armed && !s->active && now >= s->arm_until) {
        disarm(s);
        // A command arriving after the arm window cannot start motion.
        if (!cmd || cmd->kind != PI_CMD_ARM) return STOPPED;
    }
    if (!cmd) return QUIET;
    if (cmd->kind == PI_CMD_ARM && !s->active) {
        disarm(s);
        s->armed = true;
        s->arm_until = now + ARM_WINDOW_US;
        return ARMED;
    }
    if (cmd->kind != PI_CMD_MOTORS) {
        disarm(s);
        return STOPPED;
    }
    int16_t l = cmd->left_milli, r = cmd->right_milli;
    if (!l && !r) {
        disarm(s);
        return STOPPED;
    }
    if (!s->armed || l < -MAX_REQUEST_MILLI || l > MAX_REQUEST_MILLI ||
        r < -MAX_REQUEST_MILLI || r > MAX_REQUEST_MILLI ||
        (s->active && (l != s->requested_left || r != s->requested_right))) {
        disarm(s);
        return REJECTED;
    }
    // Bench only: left request maps to M1, right request maps to M2.
    // Positive means the driver's positive direction, not yet calibrated forward.
    s->a = output_for(l);
    s->b = output_for(r);
    if (!s->a && !s->b) {
        disarm(s);
        return STOPPED;
    }
    if (!s->active) {
        s->active = true;
        s->session_until = now + MAX_SESSION_US;
        s->requested_left = l;
        s->requested_right = r;
    }
    return ACCEPTED;
}

#ifdef PARTNER_BENCH_HOST_TEST
#include <assert.h>
#include <stdio.h>
int main(void)
{
    bench_t s = {0};
    assert(output_for(0)==0 && output_for(100)==4 && output_for(200)==8);
    assert(output_for(300)==11 && output_for(-300)==-11);
    pi_cmd_t arm = {.kind = PI_CMD_ARM};
    pi_cmd_t left = {.kind = PI_CMD_MOTORS, .left_milli=300};
    pi_cmd_t reverse = {.kind = PI_CMD_MOTORS, .left_milli=-300};
    pi_cmd_t right = {.kind = PI_CMD_MOTORS, .right_milli=300};
    pi_cmd_t both = {.kind = PI_CMD_MOTORS, .left_milli=300, .right_milli=300};
    pi_cmd_t zero = {.kind = PI_CMD_MOTORS};
    pi_cmd_t over = {.kind = PI_CMD_MOTORS, .left_milli=301};
    assert(step(&s,0,false,false,false,&arm)==INTERLOCK_STOP && !s.armed);
    assert(step(&s,0,true,false,false,&left)==REJECTED && !s.a);
    assert(step(&s,0,true,false,false,&arm)==ARMED);
    assert(step(&s,1000000,true,false,true,&left)==ACCEPTED && s.a==11 && !s.b);
    assert(step(&s,1100000,true,false,false,&left)==ACCEPTED);
    assert(step(&s,1250000,true,false,true,&left)==WATCHDOG_STOP && !s.a && !s.armed);
    assert(step(&s,1300000,true,false,false,&left)==REJECTED);
    assert(step(&s,2000000,true,false,false,&arm)==ARMED);
    assert(step(&s,2001000,true,false,false,&reverse)==ACCEPTED && s.a==-11);
    assert(step(&s,2002000,true,false,false,&right)==REJECTED && !s.a && !s.b);
    assert(step(&s,3000000,true,false,false,&arm)==ARMED);
    assert(step(&s,3001000,true,false,false,&right)==ACCEPTED && s.b==11 && !s.a);
    assert(step(&s,3002000,true,true,false,NULL)==STOPPED && !s.b && !s.armed);
    assert(step(&s,4000000,true,false,false,&arm)==ARMED);
    assert(step(&s,4001000,true,false,false,&both)==ACCEPTED && s.a==11 && s.b==11);
    assert(step(&s,5501000,true,false,false,&both)==SESSION_STOP && !s.a && !s.b);
    assert(step(&s,6000000,true,false,false,&arm)==ARMED);
    assert(step(&s,6001000,true,false,false,&over)==REJECTED && !s.armed);
    assert(step(&s,7000000,true,false,false,&arm)==ARMED);
    assert(step(&s,7000000+ARM_WINDOW_US,true,false,false,&left)==STOPPED && !s.armed);
    assert(step(&s,18000000,true,false,false,&arm)==ARMED);
    // A first request after 9 s is accepted while the motor was stationary.
    assert(step(&s,27000000,true,false,true,&both)==ACCEPTED);
    assert(step(&s,27001000,false,false,false,NULL)==INTERLOCK_STOP && !s.a && !s.b);
    assert(step(&s,28000000,true,false,false,&arm)==ARMED);
    assert(step(&s,28001000,true,false,false,&both)==ACCEPTED);
    assert(step(&s,28002000,true,false,false,&zero)==STOPPED && !s.a && !s.b);
    puts("PASS partner bench: startup, directions, arming, cap, watchdog, session limit, interlock, stop");
    return 0;
}
#else
#include <stdio.h>
#include <stdarg.h>
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "io_sabertooth.h"

static void report(const char *fmt, ...)
{
    char buf[180];
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (n > 0) {
        size_t len = (size_t)n < sizeof(buf) ? (size_t)n : sizeof(buf)-1;
        (void)usb_serial_jtag_write_bytes(buf, len, 0);
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(io_sabertooth_init());
    ESP_ERROR_CHECK(comms_init());
    ESP_ERROR_CHECK(comms_set_timeout(WATCHDOG_MS));
    bench_t s = {0};
    bool fault = false;
    int64_t next_motor = 0;
    report("PARTNER COMMAND BENCH; ARM then one M:left,right line; STOP to disarm.\r\n");
    report("enable=%d max_request=0.300 max_output=%d watchdog=%dms max_session=%lldms\r\n",
           BENCH_MOTION_VERIFIED, (int)output_for(MAX_REQUEST_MILLI), WATCHDOG_MS, MAX_SESSION_US/1000LL);
    if (!BENCH_MOTION_VERIFIED)
        report("MOTION INHIBITED: bench safety review required.\r\n");
    while (1) {
        bool expired_before = comms_is_timed_out();
        comms_poll();
        bool stop = comms_take_stop_request();
        pi_cmd_t cmd;
        bool fresh = comms_get_latest_cmd(&cmd);
        sabertooth_readings_t fb = io_sabertooth_get();
        bool healthy = BENCH_MOTION_VERIFIED && !fault && fb.valid_mask == 31 && fb.value[0] > 0;
        int64_t now = esp_timer_get_time();
        bool was_moving = s.a || s.b;
        result_t result = step(&s, now, healthy, stop,
                               expired_before || comms_is_timed_out(),
                               fresh ? &cmd : NULL);
        if (now >= next_motor || (was_moving && !s.a && !s.b) || stop || result==ACCEPTED) {
            if (io_sabertooth_set_motors(s.a,s.b) != ESP_OK) {
                disarm(&s);
                (void)io_sabertooth_stop();
                if (!fault) report("FAULT: driver write failed; latched until reboot.\r\n");
                result = fault ? QUIET : INTERLOCK_STOP;
                fault = true;
            }
            next_motor = now + 20000;
        }
        switch (result) {
        case ARMED: report("ARMED for first command (%llds); motion still zero.\r\n", ARM_WINDOW_US/1000000LL); break;
        case ACCEPTED: report("ACCEPTED M1=%d M2=%d; watchdog %dms\r\n", (int)s.a,(int)s.b,WATCHDOG_MS); break;
        case STOPPED: report("STOP requested; disarmed.\r\n"); break;
        case REJECTED: report("REJECTED: ARM first, within +/-0.300, no direction changes during pulse.\r\n"); break;
        case WATCHDOG_STOP: report("STOP requested: watchdog; disarmed.\r\n"); break;
        case SESSION_STOP: report("STOP requested: session limit; disarmed.\r\n"); break;
        case INTERLOCK_STOP:
            report("INHIBITED: enable=%d feedback=%u/31 battery=%.1fV fault=%d\r\n",
                   BENCH_MOTION_VERIFIED, (unsigned)fb.valid_mask, (double)fb.value[0]/10.0, (int)fault);
            break;
        default: break;
        }
        io_sabertooth_poll();
        vTaskDelay(1);
    }
}
#endif
#endif
