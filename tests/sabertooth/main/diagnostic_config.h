#pragma once
// 0: parsed driver feedback; 1: raw UART query; 2: isolated UART loopback.
#define SABERTOOTH_DIAGNOSTIC 0

// Loopback mode only; default is the shared motor UART on D0/D1.
// To retest a different physical pair, replace these with its GPIO numbers.
#define LOOPBACK_TX_GPIO SABERTOOTH_TX_GPIO
#define LOOPBACK_RX_GPIO SABERTOOTH_RX_GPIO
// 0: physical jumper between TX and RX; 1: internal loopback (no jumper).
#define LOOPBACK_INTERNAL 0
