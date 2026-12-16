#include <stdio.h>
#include <stdbool.h>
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

void app_main(void)
{
    ESP_ERROR_CHECK(io_sabertooth_init());
    usb_serial_jtag_driver_config_t cfg = {.rx_buffer_size=256,.tx_buffer_size=256};
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    int16_t a=0,b=0;
    int64_t end=0, next=0;
    bool armed=false, fault=false;
    const char menu[]="a=arm one pulse, 1/2=M1 +/- , 3/4=M2 +/- , x=stop; 300ms max\r\n";
    usb_serial_jtag_write_bytes(menu,sizeof(menu)-1,0);
#if !BENCH_MOTION_VERIFIED
    const char status[]="MOTION INHIBITED: bench safety review required.\r\n";
    usb_serial_jtag_write_bytes(status,sizeof(status)-1,0);
#endif
    while (1) {
        int64_t now=esp_timer_get_time();
        unsigned char c;
        if (now>=end || io_sabertooth_get().valid_mask!=31) { if (a || b) next=0; a=b=0; }
        if (usb_serial_jtag_read_bytes(&c,1,0)==1) {
            if (c=='x') { a=b=0; armed=false; next=0; }
            else if (c=='a' && !a && !b && !fault) { armed=true; end=now+1000000; }
            else if (armed && now<end && BENCH_MOTION_VERIFIED && !fault &&
                     io_sabertooth_get().valid_mask==31 && c>='1' && c<='4') {
                a=c=='1'?TEST_OUTPUT:c=='2'?-TEST_OUTPUT:0;
                b=c=='3'?TEST_OUTPUT:c=='4'?-TEST_OUTPUT:0;
                end=now+PULSE_US; armed=false; next=0;
            } else if (c!='\r' && c!='\n') { a=b=0; armed=false; next=0; }
        }
        if (now>=next) {
            if (io_sabertooth_set_motors(a,b)!=ESP_OK) {
                fault=true; a=b=0; armed=false;
                (void)io_sabertooth_stop();
            }
            next=now+20000;
        }
        io_sabertooth_poll();
        vTaskDelay(1);
    }
}
