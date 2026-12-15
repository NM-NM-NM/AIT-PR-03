#pragma once

#include "phydat.h"

void saul_init(void);
int saul_get_temperature(phydat_t *temperature);
int saul_get_led(phydat_t *led_data);
int saul_set_led(const phydat_t *led_data);
