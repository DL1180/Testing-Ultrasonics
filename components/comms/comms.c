#include "comms.h"
#include "driver/usb_serial_jtag.h"
#include "esp_timer.h"
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define USB_BUFFER_SIZE 256
#define RX_TIMEOUT_US 100000LL
#define RX_CHUNKS_PER_POLL 4
#define RX_LINE_SIZE 96

static bool initialized, cmd_valid, cmd_new, stop_request, discard_line;
static pi_cmd_t latest_cmd;
static uint32_t timeout_ms = 250;
static int64_t last_cmd_us, last_byte_us;
static char rx[RX_LINE_SIZE];
static size_t rx_used;
static uint8_t tx[256];
static size_t tx_len, tx_offset;

static void flush_tx(void)
{
    if (!tx_len) return;
    int n = usb_serial_jtag_write_bytes(tx + tx_offset, tx_len - tx_offset, 0);
    if (n <= 0) return;
    tx_offset += (size_t)n;
    if (tx_offset >= tx_len) tx_len = tx_offset = 0;
}

static const char *skip_space(const char *p)
{
    while (*p == ' ' || *p == '\t') ++p;
    return p;
}

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

// Decimal number (including scientific notation), not hex, NaN or infinity.
// Accept only normalized values in [-1, 1], then quantize to thousandths.
static bool parse_normalized(const char **cursor, int16_t *out)
{
    const char *start = skip_space(*cursor), *p = start;
    if (*p == '+' || *p == '-') ++p;
    bool digits = false;
    while (is_digit(*p)) { digits = true; ++p; }
    if (*p == '.') {
        ++p;
        while (is_digit(*p)) { digits = true; ++p; }
    }
    if (!digits) return false;
    if (*p == 'e' || *p == 'E') {
        ++p;
        if (*p == '+' || *p == '-') ++p;
        if (!is_digit(*p)) return false;
        while (is_digit(*p)) ++p;
    }
    char *end = NULL;
    double v = strtod(start, &end);
    if (end != p || !(v >= -1.0 && v <= 1.0)) return false;
    double scaled = v * COMMS_WHEEL_SCALE;
    *out = (int16_t)(scaled >= 0 ? scaled + 0.5 : scaled - 0.5);
    *cursor = skip_space(p);
    return true;
}

static bool parse_line(const char *line, pi_cmd_t *out)
{
    *out = (pi_cmd_t){0};
    if (!strcmp(line,"STOP")) out->kind = PI_CMD_STOP;
    else if (!strcmp(line,"RESET")) out->kind = PI_CMD_RESET;
    else if (!strcmp(line,"ARM")) out->kind = PI_CMD_ARM;
    else if (line[0] == 'M' && (line[1] == ':' || line[1] == ',')) {
        const char *p = line + 2;
        if (!parse_normalized(&p,&out->left_milli) || *p != ',') return false;
        ++p;
        if (!parse_normalized(&p,&out->right_milli) || *p != '\0') return false;
        out->kind = PI_CMD_MOTORS;
    } else return false;
    return true;
}

static void reject_command(void)
{
    cmd_valid = cmd_new = false;
    stop_request = true;
}

static void accept_line(void)
{
    pi_cmd_t cmd;
    rx[rx_used] = '\0';
    if (!parse_line(rx,&cmd)) {
        reject_command();
        return;
    }
    if (cmd.kind == PI_CMD_STOP || cmd.kind == PI_CMD_RESET)
        stop_request = true;
    latest_cmd = cmd;
    cmd_valid = cmd_new = true;
    last_cmd_us = esp_timer_get_time();
}

// Reject an entire malformed or overlong line, including its suffix.
static void receive_byte(uint8_t b)
{
    if (b == '\r' || b == '\n') {
        if (!discard_line && rx_used) accept_line();
        rx_used = 0;
        discard_line = false;
        return;
    }
    if (discard_line) return;
    if ((b < 32 && b != '\t') || b > 126 || rx_used >= sizeof(rx)-1) {
        reject_command();
        discard_line = true;
        rx_used = 0;
        return;
    }
    rx[rx_used++] = (char)b;
}

esp_err_t comms_init(void)
{
    if (initialized) return ESP_OK;
    usb_serial_jtag_driver_config_t cfg = {
        .rx_buffer_size = USB_BUFFER_SIZE, .tx_buffer_size = USB_BUFFER_SIZE,
    };
    esp_err_t err = usb_serial_jtag_driver_install(&cfg);
    if (err != ESP_OK) return err;
    initialized = true;
    return ESP_OK;
}

void comms_poll(void)
{
    if (!initialized) return;
    if (rx_used && esp_timer_get_time() - last_byte_us >= RX_TIMEOUT_US) {
        reject_command();
        rx_used = 0;
        discard_line = true;
    }
    uint8_t buf[64];
    for (int chunk = 0; chunk < RX_CHUNKS_PER_POLL; chunk++) {
        int n = usb_serial_jtag_read_bytes(buf, sizeof(buf), 0);
        if (n < 0) { reject_command(); break; }
        if (!n) break;
        for (int i = 0; i < n; i++) {
            last_byte_us = esp_timer_get_time();
            receive_byte(buf[i]);
        }
    }
    if (comms_is_timed_out()) cmd_new = false;
    flush_tx();
}

bool comms_is_timed_out(void)
{
    return !initialized || !cmd_valid ||
        esp_timer_get_time() - last_cmd_us >= (int64_t)timeout_ms * 1000;
}

esp_err_t comms_set_timeout(uint32_t ms)
{
    if (!ms) return ESP_ERR_INVALID_ARG;
    timeout_ms = ms;
    return ESP_OK;
}

bool comms_get_latest_cmd(pi_cmd_t *out)
{
    if (!out || !cmd_new || comms_is_timed_out()) return false;
    *out = latest_cmd;
    cmd_new = false;
    return true;
}

bool comms_take_stop_request(void)
{
    bool stop = stop_request;
    stop_request = false;
    return stop;
}

// Queue all indexed distance lines and the unchanged STATUS line together.
esp_err_t comms_send_csv(const float *distances_m, unsigned count,
                         const full_status_t *s)
{
    if (!initialized || !distances_m || !s || count < 1 || count > 3)
        return ESP_ERR_INVALID_ARG;
    flush_tx();
    if (tx_len) return ESP_ERR_NO_MEM;
    char line[sizeof(tx)];
    size_t used = 0;
    for (unsigned i = 0; i < count; ++i) {
        float d = distances_m[i];
        if (!(d >= 0.02f && d <= 4.0f)) d = -1.0f;
        int n = snprintf(line + used, sizeof(line) - used,
                         "DIST%u,%.3f\n", i, (double)d);
        if (n < 0 || (size_t)n >= sizeof(line) - used) return ESP_FAIL;
        used += (size_t)n;
    }
    int n = snprintf(line + used, sizeof(line) - used,
        "STATUS,%u,%u,%u,%u,%u,%d,%d,%d,%d,%d\n",
        (unsigned)s->mode, (unsigned)s->safety_flags, (unsigned)s->fault_flags,
        (unsigned)s->drive_mv, (unsigned)s->saber_valid,
        (int)s->saber_value[0], (int)s->saber_value[1],
        (int)s->saber_value[2], (int)s->saber_value[3], (int)s->saber_value[4]);
    if (n < 0 || (size_t)n >= sizeof(line) - used) return ESP_FAIL;
    tx_len = used + (size_t)n;
    tx_offset = 0;
    memcpy(tx, line, tx_len);
    flush_tx();
    return ESP_OK;
}
