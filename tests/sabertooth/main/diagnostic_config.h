#pragma once
// 0: parsed driver feedback; 1: raw UART query; 2: isolated UART loopback.
// Default to the alternate-pin physical loopback while diagnosing the board.
#define SABERTOOTH_DIAGNOSTIC 2

// Loopback mode only. XIAO ESP32-S3 Plus: D17=GPIO13, D18=GPIO12.
// To retest D6/D7, use 43/44. To retest D0/D1, use 1/2.
#define LOOPBACK_TX_GPIO 13
#define LOOPBACK_RX_GPIO 12
// 0: physical jumper between TX and RX; 1: internal loopback (no jumper).
#define LOOPBACK_INTERNAL 0
