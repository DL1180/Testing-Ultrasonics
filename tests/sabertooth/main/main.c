#include "diagnostic_config.h"
#include "io_sabertooth.h"

#if SABERTOOTH_DIAGNOSTIC == 0

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

// Stationary diagnostic only: never request nonzero motor output.
void app_main(void)
{
    ESP_ERROR_CHECK(io_sabertooth_init());
    int64_t next_stop = 0, next_print = 0;
    while (1) {
        int64_t now = esp_timer_get_time();
        if (now >= next_stop) {
            ESP_ERROR_CHECK(io_sabertooth_stop());
            next_stop = now + 20000;
        }
        io_sabertooth_poll();
        if (now >= next_print) {
            sabertooth_readings_t r = io_sabertooth_get();
            const char *names[] = {"Battery V", "M1 A", "M2 A", "M1 C", "M2 C"};
            for (unsigned i = 0; i < 5; i++) {
                if (r.valid_mask & (1U << i))
                    printf("%s=%.1f ", names[i],
                           r.value[i] / (i < 3 ? 10.0 : 1.0));
                else
                    printf("%s=NA ", names[i]);
            }
            printf("\n");
            next_print = now + 500000;
        }
        vTaskDelay(1);
    }
}

#elif SABERTOOTH_DIAGNOSTIC == 1 || SABERTOOTH_DIAGNOSTIC == 2
#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Stationary diagnostics. Never use loopback with a connected motor driver.
// For raw mode, keep motor leads disconnected and verify driver bench power.
void app_main(void)
{
    const uart_config_t cfg = {
        .baud_rate=9600,.data_bits=UART_DATA_8_BITS,
        .parity=UART_PARITY_DISABLE,.stop_bits=UART_STOP_BITS_1,
        .flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_1,&cfg));
    // Raw feedback uses the shared motor UART. Loopback can override the pins.
#if SABERTOOTH_DIAGNOSTIC == 2
    const int tx_gpio = LOOPBACK_TX_GPIO, rx_gpio = LOOPBACK_RX_GPIO;
#else
    const int tx_gpio = SABERTOOTH_TX_GPIO, rx_gpio = SABERTOOTH_RX_GPIO;
#endif
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1,tx_gpio,rx_gpio,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1,256,0,0,NULL,0));
#if SABERTOOTH_DIAGNOSTIC == 1
    const char q[]="M1: getb\r\n";
#else
    ESP_ERROR_CHECK(uart_set_loop_back(UART_NUM_1, LOOPBACK_INTERNAL != 0));
    printf("UART1 loopback: TX GPIO%d RX GPIO%d (%s)\n",
           tx_gpio, rx_gpio, LOOPBACK_INTERNAL ? "internal, no jumper" : "physical, jumper required");
    const char q[]="LOOPBACK\r\n";
#endif
    uint8_t buf[128];
    while (1) {
        ESP_ERROR_CHECK(uart_flush_input(UART_NUM_1));
        int tx=uart_write_bytes(UART_NUM_1,q,sizeof(q)-1);
        int n=uart_read_bytes(UART_NUM_1,buf,sizeof(buf),pdMS_TO_TICKS(200));
        printf("TX=%d RX=%d ",tx,n);
        if(n>0) {
            fwrite(buf,1,n,stdout);
            printf(" HEX:");
            for(int i=0;i<n;i++) printf(" %02X",(unsigned)buf[i]);
        }
#if SABERTOOTH_DIAGNOSTIC == 2
        printf(" %s",n==(int)(sizeof(q)-1) && !memcmp(buf,q,sizeof(q)-1)?"PASS":"FAIL");
#endif
        printf("\n");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
#else
#error "Choose SABERTOOTH_DIAGNOSTIC 0, 1 or 2"
#endif
