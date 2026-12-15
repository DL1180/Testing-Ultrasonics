#include <stdio.h>
#include <string.h>
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
void app_main(void) {
    const uart_config_t cfg = {.baud_rate=9600,.data_bits=UART_DATA_8_BITS,.parity=UART_PARITY_DISABLE,.stop_bits=UART_STOP_BITS_1,.flow_ctrl=UART_HW_FLOWCTRL_DISABLE,.source_clk=UART_SCLK_DEFAULT};
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_1,&cfg));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1,43,44,UART_PIN_NO_CHANGE,UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1,256,0,0,NULL,0));
    const char q[]="LOOPBACK\r\n";
    uint8_t b[128];
    while (1) {
        ESP_ERROR_CHECK(uart_flush_input(UART_NUM_1));
        int tx=uart_write_bytes(UART_NUM_1,q,sizeof(q)-1);
        int n=uart_read_bytes(UART_NUM_1,b,sizeof(b),pdMS_TO_TICKS(200));
        printf("TX=%d RX=%d ",tx,n);
        if(n>0){fwrite(b,1,n,stdout);printf(" HEX:");for(int i=0;i<n;i++)printf(" %02X",b[i]);}
        printf(" %s",n==sizeof(q)-1 && !memcmp(b,q,sizeof(q)-1)?"PASS":"FAIL");
        printf("\n");vTaskDelay(pdMS_TO_TICKS(500));
    }
}
