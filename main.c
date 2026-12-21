#include <stdbool.h>
#include <stdio.h>

#include "application/gcoap_receiver.h"
#include "application/saul_receiver.h"
#include "application/gcoap_sender.h"
#include "application/cord_rd_discovery.h"
#include "net/cord/ep_standalone.h"

static void _on_cord_ep_event(cord_ep_standalone_event_t event)
{
    switch (event) {
        case CORD_EP_REGISTERED:
            puts("CoRE RD: registration successful");
            break;
        case CORD_EP_DEREGISTERED:
            puts("CoRE RD: registration lost or removed");
            cord_rd_discovery_reset();
            break;
        case CORD_EP_UPDATED:
            puts("CoRE RD: registration refreshed");
            break;
    }
}

int main(void)
{
    saul_init();
    gcoap_server_init();
    cord_ep_standalone_reg_cb(_on_cord_ep_event);
    cord_rd_discovery_start();
    gcoap_client_init();
    // puts("test");
    while(1) {
        
    }
}
