#include "stdio.h"

#include "application/gcoap_receiver.h"
#include "application/saul_receiver.h"
#include "application/gcoap_sender.h"

int main(void)
{
    saul_init();
    gcoap_server_init();
    gcoap_client_init();
    // puts("test");
    while(1) {
        
    }
}
