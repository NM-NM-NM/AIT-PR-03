#pragma once

#include <stdint.h>

#include "saul.h"
#include "phydat.h"

typedef struct {
    uint8_t type;
    unsigned occurrence;
} saul_selector_t;

void saul_init(void);
int saul_receiver_read(const saul_selector_t *selector, phydat_t *data);
int saul_receiver_write(const saul_selector_t *selector, const phydat_t *data);
