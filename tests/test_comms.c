/* Host test for the actual ESP32 communication module using fake USB/time. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "comms.h"
#include "driver/usb_serial_jtag.h"

static int64_t now_us;
static char incoming[1024], outgoing[1024];
static size_t in_len, in_pos, out_len;
int64_t esp_timer_get_time(void) { return now_us; }
esp_err_t usb_serial_jtag_driver_install(const usb_serial_jtag_driver_config_t *cfg)
{ (void)cfg; return ESP_OK; }
int usb_serial_jtag_read_bytes(void *buf, size_t len, uint32_t ticks)
{
    (void)ticks;
    if (len>in_len-in_pos) len=in_len-in_pos;
    memcpy(buf,incoming+in_pos,len);
    in_pos+=len;
    return (int)len;
}
int usb_serial_jtag_write_bytes(const void *buf, size_t len, uint32_t ticks)
{
    (void)ticks;
    assert(out_len+len<sizeof(outgoing));
    memcpy(outgoing+out_len,buf,len);
    out_len+=len;
    outgoing[out_len]=0;
    return (int)len;
}
static void send_bytes(const void *buf, size_t len)
{
    assert(len<sizeof(incoming));
    memcpy(incoming,buf,len);
    in_pos=0; in_len=len;
    comms_poll();
}
static void send(const char *s) { send_bytes(s,strlen(s)); }
static void expect(pi_cmd_kind_t kind, int l, int r)
{
    pi_cmd_t c;
    assert(comms_get_latest_cmd(&c));
    assert(c.kind==kind && c.left_milli==l && c.right_milli==r);
    assert(!comms_get_latest_cmd(&c));
}
static void invalid(const char *s)
{
    send(s);
    pi_cmd_t c;
    assert(!comms_get_latest_cmd(&c));
    assert(comms_take_stop_request());
    assert(comms_is_timed_out());
}
int main(void)
{
    assert(comms_init()==ESP_OK);
    assert(comms_set_timeout(250)==ESP_OK);
    assert(comms_set_timeout(0)==ESP_ERR_INVALID_ARG);
    assert(comms_is_timed_out());
    send("M:0.2,"); // partial line must not be accepted
    pi_cmd_t c;
    assert(!comms_get_latest_cmd(&c));
    now_us+=2000;
    send("-0.2\r\n");
    expect(PI_CMD_MOTORS,200,-200);
    assert(!comms_take_stop_request());
    send("M, +1.0, -1\n"); expect(PI_CMD_MOTORS,1000,-1000);
    send("M:.5,-5e-1\n"); expect(PI_CMD_MOTORS,500,-500);
    send("M:0.000,0.000\n"); expect(PI_CMD_MOTORS,0,0);
    invalid("M:1.1,0\n");
    invalid("M:0,NaN\n");
    invalid("M:0,inf\n");
    invalid("M:0x1p0,0\n");
    invalid("M:0,0junk\n");
    invalid("M:0,\n");
    invalid("M:0,0,0\n");
    invalid("M:0,0e\n");
    invalid("GARBAGE\n");
    send("RESET\n"); expect(PI_CMD_RESET,0,0); assert(comms_take_stop_request());
    send("ARM\n"); expect(PI_CMD_ARM,0,0); assert(!comms_take_stop_request());
    send("STOP\nM:0.1,0.2\n"); expect(PI_CMD_MOTORS,100,200);
    assert(comms_take_stop_request()); // stop sticky even if M follows
    send("RESET\nARM\n"); expect(PI_CMD_ARM,0,0);
    assert(comms_take_stop_request()); // main cannot arm in same poll
    send("M:0,0\n"); expect(PI_CMD_MOTORS,0,0);
    now_us+=249999; assert(!comms_is_timed_out());
    now_us+=1; assert(comms_is_timed_out());
    send("M:0."); now_us+=100000; comms_poll();
    assert(comms_take_stop_request()); assert(comms_is_timed_out());
    send("M:0,0\n"); // suffix after timed-out partial line is discarded
    assert(!comms_get_latest_cmd(&c));
    send("M:0,0\n"); expect(PI_CMD_MOTORS,0,0);
    char big[125];
    memset(big,'9',sizeof(big));
    memcpy(big+sizeof(big)-6,"M:0,0\n",6);
    send_bytes(big,sizeof(big));
    assert(comms_take_stop_request()); assert(comms_is_timed_out());
    assert(!comms_get_latest_cmd(&c));
    send("M:0,0\n"); expect(PI_CMD_MOTORS,0,0);
    const char binary[]={'M',':','0',',',0,'0','\n'};
    send_bytes(binary,sizeof(binary)); assert(comms_take_stop_request());
    assert(comms_is_timed_out());
    send("STOP\n"); expect(PI_CMD_STOP,0,0); assert(comms_take_stop_request());
    float distances[]={0.35f,0.62f,-1.0f};
    full_status_t status={.mode=2,.safety_flags=104,.drive_mv=27000,.saber_valid=31,
                          .saber_value={270,0,0,25,26}};
    assert(comms_send_csv(distances,3,&status)==ESP_OK);
    assert(!strcmp(outgoing,"DIST0,0.350\nDIST1,0.620\nDIST2,-1.000\n"
                            "STATUS,2,104,0,27000,31,270,0,0,25,26\n"));
    assert(comms_send_csv(distances,4,&status)==ESP_ERR_INVALID_ARG);
    puts("PASS communications: left/right ASCII, framing, invalid data, timeout, sticky stop, indexed distances");
    return 0;
}
