#pragma once
// Default inhibits physical motion until qualified commissioning is complete.
// Set to the number physically installed (1–4), in US1..US4 order.
#define INSTALLED_SENSORS 4
#if INSTALLED_SENSORS < 1 || INSTALLED_SENSORS > 4
#error "INSTALLED_SENSORS must be 1 through 4"
#endif
#define HARDWARE_COMMISSIONED 0
