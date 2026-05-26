#ifndef TASK3_C3_HTTP_H
#define TASK3_C3_HTTP_H

#include "task3.h"

#define TASK3_C3_SSID_MAX   64U
#define TASK3_C3_PWD_MAX    64U
#define TASK3_C3_IP_MAX     16U
#define TASK3_C3_PORT_MAX    6U

typedef struct
{
    bool initialized;
    bool wifi_connected;
    bool tcp_connected;
    uint32_t uart_periph;
    char ssid[TASK3_C3_SSID_MAX];
    char password[TASK3_C3_PWD_MAX];
    char server_ip[TASK3_C3_IP_MAX];
    char server_port[TASK3_C3_PORT_MAX];
    char last_html[256];
} task3_c3_http_t;

void task3_c3_http_init(task3_c3_http_t *context);
bool task3_c3_http_configure(task3_c3_http_t *context,
                             uint32_t uart_periph,
                             const char *ssid,
                             const char *password,
                             const char *server_ip,
                             const char *server_port);
bool task3_c3_http_tick(task3_c3_http_t *context, const task3_sample_t *sample);
void task3_c3_http_build_html(const task3_sample_t *sample, char *html_out, uint32_t html_out_size);

#endif
