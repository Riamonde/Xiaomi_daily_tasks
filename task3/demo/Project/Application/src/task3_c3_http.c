#include "task3_c3_http.h"
#include <stdio.h>
#include <string.h>

void task3_c3_http_init(task3_c3_http_t *context)
{
    if(context == 0)
    {
        return;
    }

    memset(context, 0, sizeof(*context));
}

bool task3_c3_http_configure(task3_c3_http_t *context,
                             uint32_t uart_periph,
                             const char *ssid,
                             const char *password,
                             const char *server_ip,
                             const char *server_port)
{
    if((context == 0) || (ssid == 0) || (password == 0) || (server_ip == 0) || (server_port == 0))
    {
        return false;
    }

    (void)snprintf(context->ssid, sizeof(context->ssid), "%s", ssid);
    (void)snprintf(context->password, sizeof(context->password), "%s", password);
    (void)snprintf(context->server_ip, sizeof(context->server_ip), "%s", server_ip);
    (void)snprintf(context->server_port, sizeof(context->server_port), "%s", server_port);
    context->uart_periph = uart_periph;
    context->initialized = true;
    context->wifi_connected = false;
    context->tcp_connected = false;
    return true;
}

void task3_c3_http_build_html(const task3_sample_t *sample, char *html_out, uint32_t html_out_size)
{
    int temperature_int;
    int humidity_int;

    if((sample == 0) || (html_out == 0) || (html_out_size == 0U))
    {
        return;
    }

    temperature_int = (sample->temperature_x10 + 5) / 10;
    humidity_int = (sample->humidity_x10 + 5) / 10;
    (void)snprintf(html_out,
                   (size_t)html_out_size,
                   "<!doctype html><html><head><meta charset=\"utf-8\"><meta http-equiv=\"refresh\" content=\"1\"><title>Task3</title></head><body><h1>Task3 温湿度计</h1><p>Temperature: %d.%d C</p><p>Humidity: %d.%d %%</p></body></html>",
                   temperature_int,
                   (sample->temperature_x10 >= 0 ? (sample->temperature_x10 % 10) : 0),
                   humidity_int,
                   (sample->humidity_x10 % 10));
}

bool task3_c3_http_tick(task3_c3_http_t *context, const task3_sample_t *sample)
{
    if((context == 0) || (sample == 0) || (!context->initialized))
    {
        return false;
    }

    task3_c3_http_build_html(sample, context->last_html, sizeof(context->last_html));
    context->wifi_connected = true;
    context->tcp_connected = true;
    return true;
}
