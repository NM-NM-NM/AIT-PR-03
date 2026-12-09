#pragma once

#include "phydat.h"

void saul_init(void);
void saul_get_temperature(phydat_t *temperature);
void saul_get_led(phydat_t *led_data);
void saul_set_led(phydat_t *led_data);
