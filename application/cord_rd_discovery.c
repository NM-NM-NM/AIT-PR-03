#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "thread.h"
#include "ztimer.h"

#include "net/af.h"
#include "net/ipv6/addr.h"
#include "net/sock/udp.h"
#include "net/coap.h"
#include "net/nanocoap.h"
#include "net/gnrc/ipv6/nib/ft.h"
#include "net/cord/ep.h"

#include "cord_rd_discovery.h"

#define RD_DISCOVERY_THREAD_STACKSIZE (THREAD_STACKSIZE_MAIN)
#define RD_DISCOVERY_INTERVAL_MS     (5000U)

static char _thread_stack[RD_DISCOVERY_THREAD_STACKSIZE];
static bool _registration_attempted;

static bool _get_primary_default_route(gnrc_ipv6_nib_ft_t *route)
{
    void *state = NULL;
    gnrc_ipv6_nib_ft_t entry;

    while (gnrc_ipv6_nib_ft_iter(NULL, 0, &state, &entry)) {
        char dst_str[IPV6_ADDR_MAX_STR_LEN];
        char next_hop_str[IPV6_ADDR_MAX_STR_LEN];

        ipv6_addr_to_str(dst_str, &entry.dst, sizeof(dst_str));
        ipv6_addr_to_str(next_hop_str, &entry.next_hop,
                         sizeof(next_hop_str));
        printf("CoRE RD discovery: NIB route dst=%s/%u next-hop=%s iface=%u primary=%u\n",
               dst_str, (unsigned)entry.dst_len, next_hop_str,
               (unsigned)entry.iface, (unsigned)entry.primary);

        if (entry.dst_len == 0) {
            *route = entry;
            return true;
        }
    }

    return false;
}

static void *_discovery_thread(void *arg)
{
    (void)arg;

    while (1) {
        puts("CoRE RD discovery: checking default route...");

        gnrc_ipv6_nib_ft_t route;
        if (!_get_primary_default_route(&route)) {
            puts("CoRE RD discovery: no IPv6 default route found; retrying");
            ztimer_sleep(ZTIMER_MSEC, RD_DISCOVERY_INTERVAL_MS);
            continue;
        }

        char next_hop_str[IPV6_ADDR_MAX_STR_LEN];
        ipv6_addr_to_str(next_hop_str, &route.next_hop,
                         sizeof(next_hop_str));
        printf("CoRE RD discovery: default route next hop %s via interface %u\n",
               next_hop_str, (unsigned)route.iface);

        if (_registration_attempted) {
            puts("CoRE RD discovery: endpoint already registered; checking periodically");
            ztimer_sleep(ZTIMER_MSEC, RD_DISCOVERY_INTERVAL_MS);
            continue;
        }

        sock_udp_ep_t rd_endpoint;
        memset(&rd_endpoint, 0, sizeof(rd_endpoint));
        rd_endpoint.family = AF_INET6;
        rd_endpoint.netif = route.iface;
        rd_endpoint.port = COAP_PORT;
        memcpy(&rd_endpoint.addr.ipv6, &route.next_hop,
               sizeof(rd_endpoint.addr.ipv6));

        char registration_interface[CONFIG_NANOCOAP_URI_MAX];
        puts("CoRE RD discovery: discovering registration interface...");

        int result = cord_ep_discover_regif(&rd_endpoint,
                                            registration_interface,
                                            sizeof(registration_interface));
        if (result != CORD_EP_OK) {
            puts("CoRE RD discovery: Resource Directory not reachable; retrying");
            ztimer_sleep(ZTIMER_MSEC, RD_DISCOVERY_INTERVAL_MS);
            continue;
        }

        printf("CoRE RD discovery: registration interface %s\n",
               registration_interface);
        puts("CoRE RD discovery: registering endpoint...");

        result = cord_ep_register(&rd_endpoint, registration_interface);
        if (result == CORD_EP_OK) {
            _registration_attempted = true;
            puts("CoRE RD discovery: registration successful");
        }
        else {
            puts("CoRE RD discovery: registration failed; retrying");
        }

        ztimer_sleep(ZTIMER_MSEC, RD_DISCOVERY_INTERVAL_MS);
    }

    return NULL;
}

void cord_rd_discovery_reset(void)
{
    _registration_attempted = false;
    puts("CoRE RD discovery: registration state reset for retry");
}

void cord_rd_discovery_start(void)
{
    puts("CoRE RD discovery: starting automatic discovery");
    thread_create(_thread_stack, sizeof(_thread_stack),
                  THREAD_PRIORITY_MAIN - 1, THREAD_CREATE_NO_STACKTEST,
                  _discovery_thread, NULL, "cord-rd-discovery");
}
