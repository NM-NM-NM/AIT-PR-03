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
#define RD_RETRY_INTERVAL_MS          (5000U)
#define RD_UPDATE_INTERVAL_MS         (30U * 60U * 1000U)

static char _thread_stack[RD_DISCOVERY_THREAD_STACKSIZE];
static bool _registration_attempted;

static void _print_discovery_result(int result)
{
    switch (result) {
        case CORD_EP_OK:
            puts("CoRE RD discovery error: unexpected success while discovering");
            break;
        case CORD_EP_TIMEOUT:
            puts("CoRE RD discovery error: discovery timed out - no RD response");
            break;
        case CORD_EP_NORD:
            puts("CoRE RD discovery error: addressed endpoint is not a Resource Directory");
            break;
        case CORD_EP_OVERFLOW:
            puts("CoRE RD discovery error: registration-interface buffer overflow");
            break;
        case CORD_EP_ERR:
        default:
            puts("CoRE RD discovery error: internal discovery error or invalid reply");
            break;
    }
}

static void _print_registration_result(int result)
{
    switch (result) {
        case CORD_EP_OK:
            puts("CoRE RD discovery: registration successful");
            break;
        case CORD_EP_TIMEOUT:
            puts("CoRE RD discovery error: registration timed out - no RD response");
            break;
        case CORD_EP_NORD:
            puts("CoRE RD discovery error: addressed endpoint is not a Resource Directory");
            break;
        case CORD_EP_OVERFLOW:
            puts("CoRE RD discovery error: registration interface name is too large");
            break;
        case CORD_EP_ERR:
        default:
            puts("CoRE RD discovery error: internal registration error or invalid reply");
            break;
    }
}

static bool _get_primary_default_route(gnrc_ipv6_nib_ft_t *route)
{
    void *state = NULL;
    gnrc_ipv6_nib_ft_t entry;

    bool iterated_entry = false;

    while (gnrc_ipv6_nib_ft_iter(NULL, 0, &state, &entry)) {
        iterated_entry = true;
        char dst_str[IPV6_ADDR_MAX_STR_LEN];
        char next_hop_str[IPV6_ADDR_MAX_STR_LEN];

        if (ipv6_addr_to_str(dst_str, &entry.dst, sizeof(dst_str)) == NULL) {
            puts("CoRE RD discovery error: unable to convert NIB destination to IPv6 text");
            continue;
        }
        if (ipv6_addr_to_str(next_hop_str, &entry.next_hop,
                             sizeof(next_hop_str)) == NULL) {
            puts("CoRE RD discovery error: unable to convert NIB next hop to IPv6 text");
            continue;
        }
        printf("CoRE RD discovery: NIB route dst=%s/%u next-hop=%s iface=%u primary=%u\n",
               dst_str, (unsigned)entry.dst_len, next_hop_str,
               (unsigned)entry.iface, (unsigned)entry.primary);

        if (entry.dst_len == 0) {
            if (ipv6_addr_is_unspecified(&entry.next_hop)) {
                puts("CoRE RD discovery error: default route has an unspecified next hop");
                continue;
            }
            if (entry.iface == 0) {
                puts("CoRE RD discovery error: default route has no valid interface ID");
                continue;
            }
            *route = entry;
            return true;
        }
    }

    if (!iterated_entry) {
        puts("CoRE RD discovery error: forwarding-table iteration returned no entries");
    }
    else {
        puts("CoRE RD discovery error: forwarding table contains no default route (dst_len=0)");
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
            ztimer_sleep(ZTIMER_MSEC, RD_RETRY_INTERVAL_MS);
            continue;
        }

        char next_hop_str[IPV6_ADDR_MAX_STR_LEN];
        if (ipv6_addr_to_str(next_hop_str, &route.next_hop,
                             sizeof(next_hop_str)) == NULL) {
            puts("CoRE RD discovery error: unable to convert default-route next hop to IPv6 text");
            ztimer_sleep(ZTIMER_MSEC, RD_RETRY_INTERVAL_MS);
            continue;
        }
        printf("CoRE RD discovery: default route next hop %s via interface %u\n",
               next_hop_str, (unsigned)route.iface);

        if (_registration_attempted) {
            int update_result = cord_ep_update();
            if (update_result == CORD_EP_OK) {
                ztimer_sleep(ZTIMER_MSEC, RD_UPDATE_INTERVAL_MS);
            }
            else {
                _registration_attempted = false;
                switch (update_result) {
                    case CORD_EP_TIMEOUT:
                        puts("CoRE RD discovery error: registration update timed out");
                        break;
                    case CORD_EP_NORD:
                        puts("CoRE RD discovery error: no active registration for update");
                        break;
                    default:
                        puts("CoRE RD discovery error: registration update failed");
                        break;
                }
                ztimer_sleep(ZTIMER_MSEC, RD_RETRY_INTERVAL_MS);
            }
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
            _print_discovery_result(result);
            puts("CoRE RD discovery: retrying in 5 seconds");
            ztimer_sleep(ZTIMER_MSEC, RD_RETRY_INTERVAL_MS);
            continue;
        }

        printf("CoRE RD discovery: registration interface %s\n",
               registration_interface);
        puts("CoRE RD discovery: registering endpoint...");

        result = cord_ep_register(&rd_endpoint, registration_interface);
        if (result == CORD_EP_OK) {
            _registration_attempted = true;
            _print_registration_result(result);
            ztimer_sleep(ZTIMER_MSEC, RD_UPDATE_INTERVAL_MS);
            continue;
        }

        _print_registration_result(result);
        puts("CoRE RD discovery: retrying in 5 seconds");
        ztimer_sleep(ZTIMER_MSEC, RD_RETRY_INTERVAL_MS);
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
    kernel_pid_t pid = thread_create(_thread_stack, sizeof(_thread_stack),
                                     THREAD_PRIORITY_MAIN - 1,
                                     THREAD_CREATE_NO_STACKTEST,
                                     _discovery_thread, NULL,
                                     "cord-rd-discovery");
    if (pid < 0) {
        printf("CoRE RD discovery error: unable to create discovery thread (PID=%d)\n",
               (int)pid);
    }
    else {
        printf("CoRE RD discovery: worker thread started (PID=%d)\n", (int)pid);
    }
}
