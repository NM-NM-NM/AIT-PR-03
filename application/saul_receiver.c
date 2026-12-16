#include "saul_receiver.h"
#include <errno.h>
#include <stdio.h>

#include "saul_reg.h"
#include "ztimer.h"

static saul_reg_t *_find_device(const saul_selector_t *selector)
{
    saul_reg_t *dev = saul_reg;
    unsigned occurrence = 0;

    while (dev) {
        if (dev->driver && (dev->driver->type == selector->type)) {
            if (occurrence == selector->occurrence) {
                return dev;
            }
            occurrence++;
        }
        dev = dev->next;
    }

    return NULL;
}



void saul_init(void)
{
    ztimer_sleep(ZTIMER_MSEC, 5000);
    unsigned count = 0;
    for (saul_reg_t *dev = saul_reg; dev; dev = dev->next) {
        count++;
    }
    printf("SAUL registry entries: %u\n", count);
}

int saul_receiver_read(const saul_selector_t *selector, phydat_t *data)
{
    if (!selector || !data) {
        return -EINVAL;
    }
    saul_reg_t *dev = _find_device(selector);
    return dev ? saul_reg_read(dev, data) : -ENODEV;
}

int saul_receiver_write(const saul_selector_t *selector, const phydat_t *data)
{
    if (!selector || !data) {
        return -EINVAL;
    }
    saul_reg_t *dev = _find_device(selector);
    return dev ? saul_reg_write(dev, data) : -ENODEV;
}
