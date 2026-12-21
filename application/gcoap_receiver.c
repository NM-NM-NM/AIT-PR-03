/*
 * SPDX-FileCopyrightText: 2015-2017 Ken Bannister
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/**
 * @ingroup     examples
 * @{
 *
 * @file
 * @brief       gcoap resources for board sensors and actuators
 *
 * @}
 */

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fmt.h"
#include "net/gcoap.h"
#include "net/ipv6/addr.h"
#include "net/gnrc/ipv6/nib/ft.h"

#include "RIOT-AIT-PR/examples/networking/coap/gcoap/gcoap_example.h"

#define ENABLE_DEBUG 0
#include "debug.h"

#include "saul_receiver.h"

#if IS_USED(MODULE_GCOAP_DTLS)
#include "net/credman.h"
#include "net/dsm.h"
#include "tinydtls_keys.h"

#define GCOAP_DTLS_CREDENTIAL_TAG 10

static const uint8_t psk_id_0[] = PSK_DEFAULT_IDENTITY;
static const uint8_t psk_key_0[] = PSK_DEFAULT_KEY;
static const credman_credential_t credential = {
    .type = CREDMAN_TYPE_PSK,
    .tag = GCOAP_DTLS_CREDENTIAL_TAG,
    .params = {
        .psk = {
            .key = { .s = psk_key_0, .len = sizeof(psk_key_0) - 1, },
            .id = { .s = psk_id_0, .len = sizeof(psk_id_0) - 1, },
        }
    },
};
#endif

static ssize_t _encode_link(const coap_resource_t *resource, char *buf,
                            size_t maxlen, coap_link_encoder_ctx_t *context);
static ssize_t _riot_board_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                   coap_request_ctx_t *ctx);
static ssize_t _stats_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                              coap_request_ctx_t *ctx);
static ssize_t _saul_request_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                     coap_request_ctx_t *ctx);
static ssize_t _ipv6_default_route_handler(coap_pkt_t *pdu, uint8_t *buf,
                                           size_t len,
                                           coap_request_ctx_t *ctx);
static ssize_t _temperature_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                    coap_request_ctx_t *ctx);
static ssize_t _switch_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                            coap_request_ctx_t *ctx);
static ssize_t _humidity_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _pressure_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _ambient_light_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _proximity_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _magnetometer_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _accelerometer_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _gyroscope_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);
static ssize_t _button_handler(coap_pkt_t *, uint8_t *, size_t, coap_request_ctx_t *);

static const saul_selector_t _temperature = { .type = SAUL_SENSE_TEMP };
static const saul_selector_t _humidity = { .type = SAUL_SENSE_HUM };
static const saul_selector_t _pressure = { .type = SAUL_SENSE_PRESS };
static const saul_selector_t _ambient_light = { .type = SAUL_SENSE_LIGHT };
static const saul_selector_t _proximity = { .type = SAUL_SENSE_PROXIMITY };
static const saul_selector_t _magnetometer = { .type = SAUL_SENSE_MAG };
static const saul_selector_t _accelerometer = { .type = SAUL_SENSE_ACCEL };
static const saul_selector_t _gyroscope = { .type = SAUL_SENSE_GYRO };
static const saul_selector_t _button = { .type = SAUL_SENSE_BTN };
static const saul_selector_t _switch = { .type = SAUL_ACT_SWITCH };
static const saul_selector_t _led_red = { .type = SAUL_ACT_SWITCH, .occurrence = 0 };
static const saul_selector_t _led_blue = { .type = SAUL_ACT_SWITCH, .occurrence = 1 };

/* CoAP resources must be sorted by path (ASCII order). */
static const coap_resource_t _resources[] = {
    { "/accelerometer", COAP_GET, _accelerometer_handler, (void *)&_accelerometer },
    { "/ambient-light", COAP_GET, _ambient_light_handler, (void *)&_ambient_light },
    { "/button", COAP_GET, _button_handler, (void *)&_button },
    { "/cli/stats", COAP_GET | COAP_PUT, _stats_handler, NULL },
    { "/gyroscope", COAP_GET, _gyroscope_handler, (void *)&_gyroscope },
    { "/humidity", COAP_GET, _humidity_handler, (void *)&_humidity },
    { "/ipv6/default-route", COAP_GET, _ipv6_default_route_handler, NULL },
    { "/led-blue", COAP_GET | COAP_PUT, _switch_handler, (void *)&_led_blue },
    { "/led-red", COAP_GET | COAP_PUT, _switch_handler, (void *)&_led_red },
    { "/magnetometer", COAP_GET, _magnetometer_handler, (void *)&_magnetometer },
    { "/pressure", COAP_GET, _pressure_handler, (void *)&_pressure },
    { "/proximity", COAP_GET, _proximity_handler, (void *)&_proximity },
    { "/riot-board", COAP_GET, _riot_board_handler, NULL },
    { "/switch", COAP_GET | COAP_PUT, _switch_handler, (void *)&_switch },
    { "/temperature", COAP_GET, _temperature_handler, (void *)&_temperature },
};

static gcoap_listener_t _listener = {
    &_resources[0],
    ARRAY_SIZE(_resources),
    GCOAP_SOCKET_TYPE_UNDEF,
    _encode_link,
    NULL,
    NULL
};

void gcoap_server_init(void)
{
    server_init();
    puts("gcoap server init");
}

static ssize_t _encode_link(const coap_resource_t *resource, char *buf,
                            size_t maxlen, coap_link_encoder_ctx_t *context)
{
    return gcoap_encode_link(resource, buf, maxlen, context);
}

static ssize_t _stats_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                              coap_request_ctx_t *ctx)
{
    (void)ctx;
    unsigned method_flag = coap_method2flag(coap_get_code_detail(pdu));

    switch (method_flag) {
        case COAP_GET: {
            gcoap_resp_init(pdu, buf, len, COAP_CODE_CONTENT);
            coap_opt_add_format(pdu, COAP_FORMAT_TEXT);
            size_t resp_len = coap_opt_finish(pdu, COAP_OPT_FINISH_PAYLOAD);
            return resp_len + fmt_u16_dec((char *)pdu->payload, req_count);
        }
        case COAP_PUT: {
            if (pdu->payload_len == 0 || pdu->payload_len > 5) {
                return gcoap_response(pdu, buf, len, COAP_CODE_BAD_REQUEST);
            }
            char payload[6] = { 0 };
            memcpy(payload, pdu->payload, pdu->payload_len);
            for (size_t i = 0; i < pdu->payload_len; i++) {
                if (payload[i] < '0' || payload[i] > '9') {
                    return gcoap_response(pdu, buf, len, COAP_CODE_BAD_REQUEST);
                }
            }
            unsigned long value = strtoul(payload, NULL, 10);
            if (value > UINT16_MAX) {
                return gcoap_response(pdu, buf, len, COAP_CODE_BAD_REQUEST);
            }
            req_count = (uint16_t)value;
            return gcoap_response(pdu, buf, len, COAP_CODE_CHANGED);
        }
    }
    return gcoap_response(pdu, buf, len, COAP_CODE_METHOD_NOT_ALLOWED);
}

static ssize_t _riot_board_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                   coap_request_ctx_t *ctx)
{
    (void)ctx;
    gcoap_resp_init(pdu, buf, len, COAP_CODE_CONTENT);
    coap_opt_add_format(pdu, COAP_FORMAT_TEXT);
    size_t resp_len = coap_opt_finish(pdu, COAP_OPT_FINISH_PAYLOAD);
    size_t board_len = strlen(RIOT_BOARD);
    if (pdu->payload_len >= board_len) {
        memcpy(pdu->payload, RIOT_BOARD, board_len);
        return resp_len + board_len;
    }
    return gcoap_response(pdu, buf, len, COAP_CODE_INTERNAL_SERVER_ERROR);
}

static ssize_t _ipv6_default_route_handler(coap_pkt_t *pdu, uint8_t *buf,
                                           size_t len,
                                           coap_request_ctx_t *ctx)
{
    (void)ctx;

    void *state = NULL;
    gnrc_ipv6_nib_ft_t route;

    while (gnrc_ipv6_nib_ft_iter(NULL, 0, &state, &route)) {
        if ((route.dst_len == 0) && route.primary) {
            char next_hop[IPV6_ADDR_MAX_STR_LEN];
            ipv6_addr_to_str(next_hop, &route.next_hop,
                             sizeof(next_hop));

            gcoap_resp_init(pdu, buf, len, COAP_CODE_CONTENT);
            coap_opt_add_format(pdu, COAP_FORMAT_JSON);
            size_t resp_len = coap_opt_finish(pdu,
                                              COAP_OPT_FINISH_PAYLOAD);

            int payload_len = snprintf((char *)pdu->payload,
                                       pdu->payload_len,
                                       "{\"nextHop\":\"%s\",\"interface\":%u}",
                                       next_hop, (unsigned)route.iface);
            if ((payload_len < 0) ||
                ((size_t)payload_len >= pdu->payload_len)) {
                return gcoap_response(pdu, buf, len,
                                      COAP_CODE_INTERNAL_SERVER_ERROR);
            }
            return resp_len + (size_t)payload_len;
        }
    }

    return gcoap_response(pdu, buf, len, COAP_CODE_SERVICE_UNAVAILABLE);
}

static ssize_t _phydat_response(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                const phydat_t *data, int dimension)
{
    if (dimension < 1 || dimension > (int)PHYDAT_DIM) {
        return gcoap_response(pdu, buf, len, COAP_CODE_INTERNAL_SERVER_ERROR);
    }
    gcoap_resp_init(pdu, buf, len, COAP_CODE_CONTENT);
    coap_opt_add_format(pdu, COAP_FORMAT_JSON);
    size_t resp_len = coap_opt_finish(pdu, COAP_OPT_FINISH_PAYLOAD);
    int payload_len;
    if (dimension == 1) {
        payload_len = snprintf((char *)pdu->payload, pdu->payload_len,
                               "{\"values\":[%d],\"scale\":%d,\"unit\":%u}",
                               data->val[0], data->scale, (unsigned)data->unit);
    }
    else if (dimension == 2) {
        payload_len = snprintf((char *)pdu->payload, pdu->payload_len,
                               "{\"values\":[%d,%d],\"scale\":%d,\"unit\":%u}",
                               data->val[0], data->val[1], data->scale,
                               (unsigned)data->unit);
    }
    else {
        payload_len = snprintf((char *)pdu->payload, pdu->payload_len,
                               "{\"values\":[%d,%d,%d],\"scale\":%d,\"unit\":%u}",
                               data->val[0], data->val[1], data->val[2],
                               data->scale, (unsigned)data->unit);
    }
    if (payload_len < 0 || (size_t)payload_len >= pdu->payload_len) {
        return gcoap_response(pdu, buf, len, COAP_CODE_INTERNAL_SERVER_ERROR);
    }
    return resp_len + (size_t)payload_len;
}

static ssize_t _saul_request_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                     coap_request_ctx_t *ctx)
{
    const saul_selector_t *selector = coap_request_ctx_get_context(ctx);
    if (!selector) {
        return gcoap_response(pdu, buf, len, COAP_CODE_INTERNAL_SERVER_ERROR);
    }
    unsigned method_flag = coap_method2flag(coap_get_code_detail(pdu));
    if (method_flag == COAP_GET) {
        phydat_t data;
        int dimension = saul_receiver_read(selector, &data);
        if (dimension <= 0) {
            uint8_t code = (dimension == -ENODEV) ? COAP_CODE_SERVICE_UNAVAILABLE
                                                   : COAP_CODE_INTERNAL_SERVER_ERROR;
            return gcoap_response(pdu, buf, len, code);
        }
        return _phydat_response(pdu, buf, len, &data, dimension);
    }
    if (method_flag == COAP_PUT) {
        if (pdu->payload_len != 1 ||
            (pdu->payload[0] != '0' && pdu->payload[0] != '1')) {
            return gcoap_response(pdu, buf, len, COAP_CODE_BAD_REQUEST);
        }
        phydat_t state = {
            .val = { (int16_t)(pdu->payload[0] - '0'), 0, 0 },
            .unit = UNIT_BOOL,
            .scale = 0
        };
        int written = saul_receiver_write(selector, &state);
        if (written == -ENOTSUP) {
            return gcoap_response(pdu, buf, len, COAP_CODE_METHOD_NOT_ALLOWED);
        }
        if (written == -ENODEV) {
            return gcoap_response(pdu, buf, len, COAP_CODE_SERVICE_UNAVAILABLE);
        }
        if (written <= 0) {
            return gcoap_response(pdu, buf, len, COAP_CODE_INTERNAL_SERVER_ERROR);
        }
        return gcoap_response(pdu, buf, len, COAP_CODE_CHANGED);
    }
    return gcoap_response(pdu, buf, len, COAP_CODE_METHOD_NOT_ALLOWED);
}

static ssize_t _temperature_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                    coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _switch_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                               coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _humidity_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                 coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _pressure_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                 coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _ambient_light_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                      coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _proximity_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                  coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _magnetometer_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                     coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _accelerometer_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                      coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _gyroscope_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                                  coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

static ssize_t _button_handler(coap_pkt_t *pdu, uint8_t *buf, size_t len,
                               coap_request_ctx_t *ctx)
{
    (void) ctx;
    return _saul_request_handler(pdu, buf, len, ctx);
}

void notify_observers(void)
{
    const coap_resource_t *stats_resource = NULL;
    for (size_t i = 0; i < ARRAY_SIZE(_resources); i++) {
        if (strcmp(_resources[i].path, "/cli/stats") == 0) {
            stats_resource = &_resources[i];
            break;
        }
    }
    if (!stats_resource) {
        return;
    }

    size_t len;
    uint8_t buf[CONFIG_GCOAP_PDU_BUF_SIZE];
    coap_pkt_t pdu;
    switch (gcoap_obs_init(&pdu, buf, CONFIG_GCOAP_PDU_BUF_SIZE, stats_resource)) {
        case GCOAP_OBS_INIT_OK:
            coap_opt_add_format(&pdu, COAP_FORMAT_TEXT);
            len = coap_opt_finish(&pdu, COAP_OPT_FINISH_PAYLOAD);
            len += fmt_u16_dec((char *)pdu.payload, req_count);
            gcoap_obs_send(buf, len, stats_resource);
            break;
        case GCOAP_OBS_INIT_UNUSED:
            DEBUG("gcoap_cli: no observer for /cli/stats\n");
            break;
        case GCOAP_OBS_INIT_ERR:
            DEBUG("gcoap_cli: error initializing /cli/stats notification\n");
            break;
    }
}

void server_init(void)
{
#if IS_USED(MODULE_GCOAP_DTLS)
    int res = credman_add(&credential);
    if (res < 0 && res != CREDMAN_EXIST) {
        printf("gcoap: cannot add credential to system: %d\n", res);
        return;
    }
    sock_dtls_t *gcoap_sock_dtls = gcoap_get_sock_dtls();
    res = sock_dtls_add_credential(gcoap_sock_dtls, GCOAP_DTLS_CREDENTIAL_TAG);
    if (res < 0) {
        printf("gcoap: cannot add credential to DTLS sock: %d\n", res);
    }
#endif
    gcoap_register_listener(&_listener);
}