#pragma once
// Default inhibits physical motion until qualified commissioning is complete.
// Set to the number physically installed (1–3), in US1..US3 order.
#define INSTALLED_SENSORS 3
#if INSTALLED_SENSORS < 1 || INSTALLED_SENSORS > 3
#error "INSTALLED_SENSORS must be 1 through 3"
#endif
#define HARDWARE_COMMISSIONED 0
