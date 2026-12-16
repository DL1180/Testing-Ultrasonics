#ifndef PARTNER_COMMAND_BENCH
#include <stdio.h>
#include <stdbool.h>
#include <stdarg.h>
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "io_sabertooth.h"

// Secured unloaded-motor or lifted-wheel bench test only. Default is zero.
// Set to 1 only after independent stop, timeout, wiring and power checks.
#define BENCH_MOTION_VERIFIED 0
#define TEST_OUTPUT 3 // Small open-loop command (3/127); not a measured speed.
#define PULSE_US 300000LL

// Best-effort nonblocking diagnostics. Never wait for USB during motor control.
static void report(const char *fmt, ...)
{
    char buf[160];
    va_list args;
    va_start(args,fmt);
    int n=vsnprintf(buf,sizeof(buf),fmt,args);
    va_end(args);
    if (n>0) {
        size_t len=(size_t)n<sizeof(buf)?(size_t)n:sizeof(buf)-1;
        (void)usb_serial_jtag_write_bytes(buf,len,0);
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(io_sabertooth_init());
    usb_serial_jtag_driver_config_t cfg = {.rx_buffer_size=256,.tx_buffer_size=256};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    int16_t a=0,b=0;
    int64_t end=0, next=0;
    bool armed=false, fault=false;
    const long long pulse_ms=PULSE_US/1000LL;
    report("a=arm one pulse, 1/2=M1 +/- , 3/4=M2 +/- , x=stop, ?=status/stop; %lldms configured\r\n",pulse_ms);
#if !BENCH_MOTION_VERIFIED
    const char status[]="MOTION INHIBITED: bench safety review required.\r\n";
    usb_serial_jtag_write_bytes(status,sizeof(status)-1,0);
#else
    report("BENCH FLAG ENABLED; output command=%d; hardware stop still required.\r\n",TEST_OUTPUT);
#endif
    while (1) {
        int64_t now=esp_timer_get_time();
        unsigned char c;
        unsigned mask=io_sabertooth_get().valid_mask;
        if (now>=end || mask!=31) {
            if (a || b) {
                next=0;
                report("STOP requested: %s\r\n",mask!=31?"driver feedback lost":"pulse elapsed");
            }
            a=b=0;
        }
        if (usb_serial_jtag_read_bytes(&c,1,0)==1) {
            if (c=='x' || c=='?') {
                a=b=0; armed=false; next=0;
                report("STOP requested; enable=%d feedback=%u/31 fault=%d\r\n",
                       BENCH_MOTION_VERIFIED,mask,(int)fault);
            } else if (c=='a' && !a && !b && !fault) {
                armed=true; end=now+1000000;
                report("ARMED (1s): enable=%d feedback=%u/31\r\n",
                       BENCH_MOTION_VERIFIED,mask);
            } else if (c>='1' && c<='4') {
                if (armed && now<end && BENCH_MOTION_VERIFIED && !fault && mask==31) {
                    a=c=='1'?TEST_OUTPUT:c=='2'?-TEST_OUTPUT:0;
                    b=c=='3'?TEST_OUTPUT:c=='4'?-TEST_OUTPUT:0;
                    end=now+PULSE_US; armed=false; next=0;
                    // This proves the ESP32 accepted the request, not physical movement.
                    report("ACCEPTED: M1=%d M2=%d for %lldms\r\n",(int)a,(int)b,pulse_ms);
                } else {
                    report("REJECTED: enable=%d arm_valid=%d feedback=%u/31 fault=%d\r\n",
                           BENCH_MOTION_VERIFIED,(int)(armed && now<end),mask,(int)fault);
                    a=b=0; armed=false; next=0;
                }
            } else if (c!='\r' && c!='\n') {
                a=b=0; armed=false; next=0;
                report("STOP requested: unrecognized or unavailable command\r\n");
            }
        }
        if (now>=next) {
            if (io_sabertooth_set_motors(a,b)!=ESP_OK) {
                if (!fault) report("FAULT: UART motor write failed; motion inhibited.\r\n");
                fault=true; a=b=0; armed=false;
                (void)io_sabertooth_stop();
            }
            next=now+20000;
        }
        io_sabertooth_poll();
        vTaskDelay(1);
    }
}
#endif
