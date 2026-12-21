#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sdkconfig.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_sntp.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_http_server.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "cJSON.h"
#include "wifi.h"
#include "spiffs.h"
#include "OTA.h"
#include "BLE.h"
#include "mqtt.h"
#include "OLED.h"
#include "power_monitor.h"

#define MAXIMUM_CONNECTION_ATTEMPTS 5
#define RECONNECT_DELAY_MICROSECONDS (30ULL * 1000000ULL)
#define WEB_SESSION_TIMEOUT_MICROSECONDS (15ULL * 60ULL * 1000000ULL)

static const char *LOG_SOURCE = "WIFI_CENTRAL";

static uint8_t connection_attempts = 0;
static bool station_connected = false;
static bool access_point_active = false;
static bool mqtt_started = false;
static esp_timer_handle_t reconnect_timer = NULL;
static TaskHandle_t time_synchronization_task_handle = NULL;
static httpd_handle_t configuration_web_server = NULL;

static char active_web_session_token[17] = {0};
static int64_t web_session_expiry_microseconds = 0;

static void delayed_restart_task(void *parameter) {
    vTaskDelay(pdMS_TO_TICKS(800));
    esp_restart();
}

static void trim_whitespace(char *input_text) {
    if (input_text == NULL)
        return;
    char *start = input_text;
    while (*start == ' ' || *start == '\t' || *start == '\r' || *start == '\n') {
        start++;
    }
    size_t current_text_length = strlen(start);
    if (start != input_text) {
        memmove(input_text, start, current_text_length + 1);
    }
    while (current_text_length > 0 &&
           (input_text[current_text_length - 1] == ' ' || input_text[current_text_length - 1] == '\t' ||
            input_text[current_text_length - 1] == '\r' || input_text[current_text_length - 1] == '\n')) {
        input_text[--current_text_length] = '\0';
    }
}

static void get_synchronized_ips(char *station_address_output, size_t station_address_capacity,
                                 char *access_point_address_output, size_t access_point_address_capacity) {
    if (station_address_output != NULL && station_address_capacity > 0) {
        strncpy(station_address_output, "Sin asignar", station_address_capacity - 1);
        station_address_output[station_address_capacity - 1] = '\0';

        esp_netif_t *station_network_interface = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (station_network_interface != NULL) {
            esp_netif_ip_info_t network_address_information;
            if (esp_netif_get_ip_info(station_network_interface, &network_address_information) == ESP_OK &&
                network_address_information.ip.addr != 0) {
                snprintf(station_address_output, station_address_capacity, IPSTR,
                         IP2STR(&network_address_information.ip));
            }
        }
    }

    if (access_point_address_output != NULL && access_point_address_capacity > 0) {
        strncpy(access_point_address_output, "192.168.4.1", access_point_address_capacity - 1);
        access_point_address_output[access_point_address_capacity - 1] = '\0';

        esp_netif_t *access_point_network_interface = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
        if (access_point_network_interface != NULL) {
            esp_netif_ip_info_t network_address_information;
            if (esp_netif_get_ip_info(access_point_network_interface, &network_address_information) ==
                    ESP_OK &&
                network_address_information.ip.addr != 0) {
                snprintf(access_point_address_output, access_point_address_capacity, IPSTR,
                         IP2STR(&network_address_information.ip));
            }
        }
    }
}

static void generate_web_session_token(void) {
    uint32_t r1 = esp_random();
    uint32_t r2 = esp_random();
    snprintf(active_web_session_token, sizeof(active_web_session_token), "%08lx%08lx", (unsigned long)r1,
             (unsigned long)r2);
    web_session_expiry_microseconds = esp_timer_get_time() + WEB_SESSION_TIMEOUT_MICROSECONDS;
}

static bool validate_web_session_token(const char *token) {
    if (token == NULL || strlen(token) == 0 || active_web_session_token[0] == '\0') {
        return false;
    }
    if (esp_timer_get_time() > web_session_expiry_microseconds) {
        active_web_session_token[0] = '\0';
        return false;
    }
    if (strcmp(token, active_web_session_token) == 0) {
        web_session_expiry_microseconds = esp_timer_get_time() + WEB_SESSION_TIMEOUT_MICROSECONDS;
        return true;
    }
    return false;
}

static bool receive_request_body(httpd_req_t *request, char *buffer, size_t buffer_capacity) {
    int total_length = request->content_len;
    if (total_length <= 0 || (size_t)total_length >= buffer_capacity) {
        return false;
    }

    int total_received = 0;
    while (total_received < total_length) {
        int return_status = httpd_req_recv(request, buffer + total_received, total_length - total_received);
        if (return_status <= 0) {
            if (return_status == HTTPD_SOCK_ERR_TIMEOUT) {
                continue;
            }
            return false;
        }
        total_received += return_status;
    }

    buffer[total_received] = '\0';
    return true;
}

static void decode_url_string(char *destination, const char *source, size_t maximum_length) {
    size_t write_index = 0;
    size_t read_index = 0;

    while (source[read_index] != '\0' && write_index + 1 < maximum_length) {
        if (source[read_index] == '%' && isxdigit((unsigned char)source[read_index + 1]) &&
            isxdigit((unsigned char)source[read_index + 2])) {
            char hex[3] = {source[read_index + 1], source[read_index + 2], '\0'};
            destination[write_index++] = (char)strtol(hex, NULL, 16);
            read_index += 3;
        } else if (source[read_index] == '+') {
            destination[write_index++] = ' ';
            read_index++;
        } else {
            destination[write_index++] = source[read_index++];
        }
    }
    destination[write_index] = '\0';
}

static bool extract_form_field(const char *body, const char *field_name, char *output_buffer,
                               size_t maximum_length) {
    size_t field_name_length = strlen(field_name);
    const char *current_position = body;

    while (current_position != NULL && *current_position != '\0') {
        if (strncmp(current_position, field_name, field_name_length) == 0 &&
            current_position[field_name_length] == '=') {
            const char *value_start = current_position + field_name_length + 1;
            const char *value_end = strchr(value_start, '&');
            size_t encoded_length =
                (value_end != NULL) ? (size_t)(value_end - value_start) : strlen(value_start);

            char encoded_buffer[192];
            if (encoded_length >= sizeof(encoded_buffer)) {
                encoded_length = sizeof(encoded_buffer) - 1;
            }
            memcpy(encoded_buffer, value_start, encoded_length);
            encoded_buffer[encoded_length] = '\0';

            decode_url_string(output_buffer, encoded_buffer, maximum_length);
            return true;
        }

        const char *next_separator = strchr(current_position, '&');
        current_position = (next_separator != NULL) ? (next_separator + 1) : NULL;
    }

    output_buffer[0] = '\0';
    return false;
}

static bool verify_caregiver_pin(const char *entered_pin) {
    if (entered_pin == NULL) {
        return false;
    }

    char clean_entered[MAXIMUM_PIN_LENGTH] = {0};
    strncpy(clean_entered, entered_pin, sizeof(clean_entered) - 1);
    trim_whitespace(clean_entered);

    char stored_security_pin[MAXIMUM_PIN_LENGTH] = {0};
    read_stored_configuration(NULL, NULL, NULL, stored_security_pin);
    trim_whitespace(stored_security_pin);

    if (strlen(stored_security_pin) == 0) {
        strncpy(stored_security_pin, CONFIG_VWRM_DEFAULT_SECURITY_PIN, sizeof(stored_security_pin) - 1);
        trim_whitespace(stored_security_pin);
    }

    bool match = (strlen(clean_entered) > 0 && strcmp(clean_entered, stored_security_pin) == 0);
    if (!match) {
        ESP_LOGW(LOG_SOURCE, "PIN web rechazado (introducido len=%u, esperado len=%u)",
                 (unsigned)strlen(clean_entered), (unsigned)strlen(stored_security_pin));
    }
    return match;
}

static esp_err_t send_mobile_safe_redirect(httpd_req_t *request, const char *firmware_target_address) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store, no-cache, must-revalidate");
    httpd_resp_set_hdr(request, "Connection", "close");

    char html[768];
    snprintf(html, sizeof(html),
             "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'>"
             "<meta name='viewport' content='width=device-width,initial-scale=1'>"
             "<meta http-equiv='refresh' content='0;url=%.64s'>"
             "<script>window.location.replace('%.64s');</script>"
             "<title>Redirigiendo...</title></head>"
             "<body style='font-family:sans-serif;text-align:center;padding:40px'>"
             "<p>Accediendo al panel...</p>"
             "<a href='%.64s' style='display:inline-block;padding:12px 20px;background:#0f4c81;color:#fff;"
             "border-radius:8px;text-decoration:none;font-weight:bold'>Continuar</a>"
             "</body></html>",
             firmware_target_address, firmware_target_address, firmware_target_address);

    return httpd_resp_send(request, html, HTTPD_RESP_USE_STRLEN);
}

static void send_common_page_head(httpd_req_t *request, const char *title) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store, no-cache, must-revalidate");
    httpd_resp_set_hdr(request, "Connection", "close");

    httpd_resp_sendstr_chunk(request, "<!DOCTYPE html><html lang='es'><head><meta charset='UTF-8'>"
                                      "<meta name='viewport' content='width=device-width,initial-scale=1'>");

    char title_buffer[128];
    snprintf(title_buffer, sizeof(title_buffer), "<title>%.64s</title>", title);
    httpd_resp_sendstr_chunk(request, title_buffer);

    httpd_resp_sendstr_chunk(
        request,
        "<style>"
        ":root{--bg:#eef1f4;--card:#ffffff;--primary:#0b4f7c;--primary-h:#083f66;"
        "--accent:#0b4f7c;--danger:#a61b1b;--danger-bg:#fbeeee;--ok:#1d6b34;--ok-bg:#edf6ef;"
        "--text:#1f2a33;--muted:#4a5864;--border:#b9c3cc;--radius:2px}"
        "*{box-sizing:border-box;margin:0;padding:0}"
        "body{font-family:'Source Sans 3','Segoe UI',Roboto,Arial,sans-serif;"
        "background:var(--bg);color:var(--text);line-height:1.45;padding:12px}"
        ".wrap{max-width:720px;margin:0 auto}"
        ".inst{background:#0b4f7c;color:#fff;margin-bottom:14px;border:1px solid #083f66}"
        ".inst .logo{background:#fff;padding:8px 16px;border-bottom:3px solid #083f66}"
        ".inst .logo img{height:62px;width:auto;display:block}"
        ".inst .brand{background:#083f66;padding:9px 16px;display:flex;align-items:center;gap:12px;flex-wrap:wrap}"
        ".inst .brand svg{flex:none}"
        ".inst .bt{flex:1;min-width:150px}"
        ".inst .bt b{display:block;font-size:19px;letter-spacing:.14em;line-height:1.1}"
        ".inst .bt span{font-size:12px;color:#cfe3f1;line-height:1.3}"
        ".inst .tools{display:flex;align-items:center;gap:8px;flex-wrap:wrap}"
        ".badge-ver{background:#0b4f7c;border:1px solid #5f93b5;padding:3px 9px;font-size:.78rem;font-weight:600}"
        ".card{background:var(--card);padding:0;margin-bottom:14px;border:1px solid var(--border)}"
        ".card h2{font-size:1.02rem;color:#fff;background:#0b4f7c;padding:8px 14px;margin:0;font-weight:600}"
        ".card .in{padding:14px}"
        ".sub{font-size:.86rem;color:var(--muted);margin:12px 14px 14px}"
        ".card>form,.card>.grid,.card>.node-box,.card>.fg,.card>.alert,.card>p:not(.sub),.card>.btn{margin-left:14px;margin-right:14px}"
        ".card>.btn{width:calc(100% - 28px);margin-bottom:14px}.card>form{margin-bottom:14px}"
        ".grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:8px;margin-bottom:14px}"
        ".stat{background:#f6f8fa;border:1px solid #d3dae0;padding:9px 10px}"
        ".stat .lbl{font-size:.72rem;text-transform:uppercase;color:var(--muted);font-weight:600;letter-spacing:.4px}"
        ".stat .val{font-size:.95rem;font-weight:700;margin-top:3px;color:var(--text);word-break:break-all}"
        ".pill{display:inline-block;padding:2px 8px;font-size:.74rem;font-weight:700;border:1px solid}"
        ".pill-ok{background:var(--ok-bg);color:var(--ok);border-color:#a9cfb3}"
        ".pill-warn{background:#fff6e5;color:#8a5200;border-color:#e6c27a}"
        ".pill-pend{background:var(--danger-bg);color:var(--danger);border-color:#e3b3b3}"
        ".alert{padding:10px 12px;margin:12px 14px;font-size:.88rem;font-weight:600;border:1px solid}"
        ".alert-err{background:var(--danger-bg);color:var(--danger);border-color:#e3b3b3}"
        ".alert-ok{background:var(--ok-bg);color:var(--ok);border-color:#a9cfb3}"
        ".fg{margin-bottom:12px}"
        "label{display:block;font-size:.82rem;font-weight:600;color:#33414d;margin-bottom:4px}"
        ".pw-box{position:relative;display:flex;align-items:center}"
        "input,select{width:100%;padding:9px 10px;border:1px solid var(--border);border-radius:2px;"
        "font-size:16px;color:var(--text);background:#fff}"
        "input:focus,select:focus{outline:2px solid #7fb0d0;border-color:var(--primary)}"
        ".eye{position:absolute;right:8px;background:none;border:none;color:var(--muted);"
        "cursor:pointer;font-size:.8rem;font-weight:600;padding:4px 6px}"
        ".btn{display:inline-block;width:100%;padding:10px 16px;background:var(--primary);color:#fff;"
        "border:1px solid #083f66;border-radius:2px;font-size:.95rem;font-weight:600;cursor:pointer;text-align:center;text-decoration:none}"
        ".btn:hover{background:var(--primary-h)}"
        ".btn-teal{background:var(--primary)}"
        ".btn-out{background:#fff;color:#0b4f7c;border:1px solid #9bb7cb;width:auto;padding:4px 12px;font-size:.82rem}"
        ".node-box{border:1px solid #d3dae0;background:#f6f8fa;padding:12px;margin-bottom:12px}"
        ".node-hdr{display:flex;justify-content:space-between;align-items:center;margin-bottom:10px;flex-wrap:wrap;gap:6px}"
        ".node-title{font-weight:700;font-size:.95rem;color:var(--primary)}"
        ".row2{display:grid;grid-template-columns:1fr 1fr;gap:10px}"
        "@media(max-width:520px){.row2{grid-template-columns:1fr}}"
        ".foot{max-width:720px;margin:6px auto 18px;padding:12px 4px;font-size:.8rem;color:var(--muted);border-top:1px solid var(--border)}"
        ".steps{margin:0 14px 14px 34px;font-size:.9rem;color:#33414d}.steps li{margin-bottom:5px}"
        "</style>"
        "<script>"
        "function tog(id,b){var e=document.getElementById(id);"
        "if(e.type==='password'){e.type='text';b.textContent='Ocultar';}else{e.type='password';b.textContent='Ver';}}"
        "function syncNet(){fetch('/api/network_status',{cache:'no-store'}).then(function(r){return r.json();}).then(function(d){"
        "var b=document.getElementById('live_ip_badge');if(b){b.textContent=d.active_ip;}"
        "var s=document.getElementById('live_sta_ip');if(s){s.textContent=d.sta_ip;}"
        "var a=document.getElementById('live_ap_ip');if(a){a.textContent=d.ap_ip;}"
        "var w=document.getElementById('live_wifi_pill');if(w){w.textContent=d.sta_connected?'Conectado':'Modo Emergencia';"
        "w.className='pill '+(d.sta_connected?'pill-ok':'pill-warn');}"
        "var q=document.getElementById('live_queue');if(q){q.textContent=d.offline_queue+' registros';}"
        "}).catch(function(){});}"
        "setInterval(syncNet,5000);"
        "</script>"
        "</head><body><div class='wrap'>");
}

#define VWRM_WEB_PAGE_FOOTER                                                                                 \
    "<div class='foot'>Proyecto de la asignatura Sistemas Basados en Computador<br>"                         \
    "E.T.S.I. de Sistemas Inform&aacute;ticos &middot; Universidad Polit&eacute;cnica de Madrid<br>"         \
    "Nodo Central VWRM &middot; Firmware " FIRMWARE_VERSION "</div></body></html>"

static void send_institutional_header(httpd_req_t *request, const char *network_address,
                                      bool with_session_tools) {
    httpd_resp_sendstr_chunk(
        request,
        "<div class='inst'><div class='logo'><img src='/logo.png' alt='Universidad Polit&eacute;cnica de Madrid &middot; ETSI Sistemas Inform&aacute;ticos'></div>"
        "<div class='brand'>"
        "<svg width='40' height='40' viewBox='0 0 40 40' role='img' aria-label='Logotipo VWRM'>"
        "<circle cx='20' cy='20' r='18' fill='none' stroke='#fff' stroke-width='2'/>"
        "<g stroke='#8cc4e8' stroke-width='1.6'><line x1='20' y1='20' x2='10' y2='11'/><line x1='20' y1='20' x2='30' y2='11'/>"
        "<line x1='20' y1='20' x2='10' y2='29'/><line x1='20' y1='20' x2='30' y2='29'/></g>"
        "<g fill='#8cc4e8'><circle cx='10' cy='11' r='2.6'/><circle cx='30' cy='11' r='2.6'/><circle cx='10' cy='29' r='2.6'/><circle cx='30' cy='29' r='2.6'/></g>"
        "<path d='M18 15h4v3h3v4h-3v3h-4v-3h-3v-4h3z' fill='#fff'/></svg>"
        "<div class='bt'><b>VWRM</b><span>VITAL-wROOM &middot; Nodo Central<br>Sistemas Basados en Computador</span></div>"
        "<div class='tools'><span id='live_ip_badge' class='badge-ver'>");
    httpd_resp_sendstr_chunk(request, network_address);
    httpd_resp_sendstr_chunk(request, "</span>");
    if (with_session_tools) {
        httpd_resp_sendstr_chunk(request, "<span class='badge-ver'>" FIRMWARE_VERSION
                                          "</span><a href='/' class='btn btn-out'>Salir</a>");
    }
    httpd_resp_sendstr_chunk(request, "</div></div></div>");
}

extern const uint8_t logo_etsisi_png_start[] asm("_binary_logo_etsisi_png_start");
extern const uint8_t logo_etsisi_png_end[] asm("_binary_logo_etsisi_png_end");

static esp_err_t handle_logo_request(httpd_req_t *request) {
    httpd_resp_set_type(request, "image/png");
    httpd_resp_set_hdr(request, "Cache-Control", "public, max-age=86400");
    return httpd_resp_send(request, (const char *)logo_etsisi_png_start,
                           logo_etsisi_png_end - logo_etsisi_png_start);
}

static esp_err_t handle_network_status_json(httpd_req_t *request) {
    char station_address[20];
    char access_point_address[20];
    get_synchronized_ips(station_address, sizeof(station_address), access_point_address,
                         sizeof(access_point_address));

    const char *active_network_address = (station_connected && strcmp(station_address, "Sin asignar") != 0)
                                             ? station_address
                                             : access_point_address;

    char json_buffer[224];
    snprintf(json_buffer, sizeof(json_buffer),
             "{\"sta_connected\":%s,\"sta_ip\":\"%s\",\"ap_ip\":\"%s\","
             "\"active_ip\":\"%s\",\"offline_queue\":%u}",
             station_connected ? "true" : "false", station_address, access_point_address,
             active_network_address, (unsigned)mqtt_get_offline_queue_count());

    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "Connection", "close");
    return httpd_resp_send(request, json_buffer, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handle_login_page_request(httpd_req_t *request) {
    char query[64] = {0};
    char error_code[12] = {0};
    if (httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK) {
        httpd_query_key_value(query, "err", error_code, sizeof(error_code));
    }

    char station_address[20];
    char access_point_address[20];
    get_synchronized_ips(station_address, sizeof(station_address), access_point_address,
                         sizeof(access_point_address));
    const char *active_network_address = (station_connected && strcmp(station_address, "Sin asignar") != 0)
                                             ? station_address
                                             : access_point_address;

    send_common_page_head(request, "VITAL-WROOM · Acceso Cuidador");

    send_institutional_header(request, active_network_address, false);
    httpd_resp_sendstr_chunk(
        request,
        "<div style='max-width:460px;margin:0 auto'>"
        "<div class='card'><h2>Acceso del personal</h2>"
        "<p class='sub'>Introduzca la contrase&ntilde;a de cuidador para gestionar el Nodo Central y los nodos sat&eacute;lite.</p>");

    if (strcmp(error_code, "1") == 0) {
        httpd_resp_sendstr_chunk(
            request,
            "<div class='alert alert-err'>PIN incorrecto. Verifica el código del cuidador e inténtalo de nuevo.</div>");
    } else if (strcmp(error_code, "2") == 0) {
        httpd_resp_sendstr_chunk(
            request,
            "<div class='alert alert-err'>La sesión ha caducado por inactividad. Introduce el PIN nuevamente.</div>");
    }

    httpd_resp_sendstr_chunk(
        request, "<form method='POST' action='/login' autocomplete='off'>"
                 "<div class='fg'><label for='pin_in'>PIN de Seguridad</label>"
                 "<div class='pw-box'><input id='pin_in' type='password' name='pin' inputmode='numeric' "
                 "placeholder='Introduce el PIN' required>"
                 "<button type='button' class='eye' onclick=\"tog('pin_in',this)\">Ver</button></div></div>"
                 "<button type='submit' class='btn'>Acceder al Panel</button>"
                 "</form>"
                 "<p style='margin-top:14px;font-size:.78rem;color:var(--muted);text-align:center'>"
                 "IP Router: <strong id='live_sta_ip'>");
    httpd_resp_sendstr_chunk(request, station_address);
    httpd_resp_sendstr_chunk(request, "</strong> · IP Local AP: <strong id='live_ap_ip'>");
    httpd_resp_sendstr_chunk(request, access_point_address);
    httpd_resp_sendstr_chunk(
        request,
        "</strong></p></div>"
        "<div class='card'><h2>C&oacute;mo acceder</h2><ol class='steps' style='margin-top:12px'>"
        "<li>Conecte el m&oacute;vil o el ordenador a la red <b>VWRM_Central_AP</b> o a la misma red que el Nodo Central.</li>"
        "<li>Abra en el navegador la direcci&oacute;n indicada arriba (http, no https).</li>"
        "<li>No hace falta conexi&oacute;n a Internet.</li></ol></div></div></div>" VWRM_WEB_PAGE_FOOTER);

    return httpd_resp_sendstr_chunk(request, NULL);
}

static esp_err_t handle_login_post_request(httpd_req_t *request) {
    char request_body[128];
    if (!receive_request_body(request, request_body, sizeof(request_body))) {
        ESP_LOGW(LOG_SOURCE, "Fallo leyendo cuerpo POST en /login (content_len=%d)", request->content_len);
        return send_mobile_safe_redirect(request, "/?err=1");
    }

    char entered_pin[MAXIMUM_PIN_LENGTH] = {0};
    extract_form_field(request_body, "pin", entered_pin, sizeof(entered_pin));

    if (!verify_caregiver_pin(entered_pin)) {
        return send_mobile_safe_redirect(request, "/?err=1");
    }

    generate_web_session_token();
    ESP_LOGI(LOG_SOURCE, "Acceso web autorizado correctamente para el cuidador");

    char redirect_url[64];
    snprintf(redirect_url, sizeof(redirect_url), "/panel?s=%.16s", active_web_session_token);
    return send_mobile_safe_redirect(request, redirect_url);
}

static esp_err_t handle_panel_page_request(httpd_req_t *request) {
    char query[96] = {0};
    char session_parameter[32] = {0};
    char success_parameter[16] = {0};

    if (httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK) {
        httpd_query_key_value(query, "s", session_parameter, sizeof(session_parameter));
        httpd_query_key_value(query, "ok", success_parameter, sizeof(success_parameter));
    }

    if (!validate_web_session_token(session_parameter)) {
        return send_mobile_safe_redirect(request, "/?err=2");
    }

    char ssid[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char network_password_buffer[MAXIMUM_PASSWORD_LENGTH] = {0};
    char thingsboard_device_token[MAXIMUM_TOKEN_LENGTH] = {0};
    char access_point_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char access_point_password_value[MAXIMUM_PASSWORD_LENGTH] = {0};

    read_stored_configuration(ssid, network_password_buffer, thingsboard_device_token, NULL);
    read_access_point_configuration(access_point_network_name, access_point_password_value);

    char station_address[20];
    char access_point_address[20];
    get_synchronized_ips(station_address, sizeof(station_address), access_point_address,
                         sizeof(access_point_address));
    const char *active_network_address = (station_connected && strcmp(station_address, "Sin asignar") != 0)
                                             ? station_address
                                             : access_point_address;

    satellite_credentials_entry_t satellite_entries[MAXIMUM_SATELLITE_NODES];
    read_all_satellite_entries(satellite_entries);

    send_common_page_head(request, "Panel de Control · VITAL-WROOM");

    char chunk[1024];

    send_institutional_header(request, active_network_address, true);

    if (strcmp(success_parameter, "sat") == 0) {
        httpd_resp_sendstr_chunk(
            request,
            "<div class='alert alert-ok'>Credenciales encoladas en memoria persistente. El nodo satélite las descargará al despertar.</div>");
    }

    snprintf(
        chunk, sizeof(chunk),
        "<div class='card'><h2>Estado del Sistema y Red</h2>"
        "<p class='sub'>Diagnóstico sincronizado en tiempo real del Nodo Central y sus interfaces de red.</p>"
        "<div class='grid'>"
        "<div class='stat'><div class='lbl'>Wi-Fi Router</div><div class='val'>"
        "<span id='live_wifi_pill' class='pill %s'>%s</span></div></div>"
        "<div class='stat'><div class='lbl'>IP Router (STA)</div><div id='live_sta_ip' class='val'>%s</div></div>"
        "<div class='stat'><div class='lbl'>IP Local (SoftAP)</div><div id='live_ap_ip' class='val'>%s</div></div>"
        "<div class='stat'><div class='lbl'>Alimentación</div><div class='val'>%s (%.2fV · %u%%)</div></div>"
        "<div class='stat'><div class='lbl'>Red SoftAP</div><div class='val'>%.32s</div></div>"
        "<div class='stat'><div class='lbl'>Cola Offline</div><div id='live_queue' class='val'>%u registros</div></div>"
        "</div></div>",
        station_connected ? "pill-ok" : "pill-warn", station_connected ? "Conectado" : "Modo Emergencia",
        station_address, access_point_address, power_monitor_get_source_string(),
        power_monitor_get_battery_voltage(), power_monitor_get_battery_percentage(),
        access_point_network_name, (unsigned)mqtt_get_offline_queue_count());
    httpd_resp_sendstr_chunk(request, chunk);

    snprintf(
        chunk, sizeof(chunk),
        "<div class='card'><h2>1. Configuración del Nodo Central</h2>"
        "<p class='sub'>Los campos de contraseña vacíos conservan su valor actual. Al guardar se reiniciará el nodo.</p>"
        "<form method='POST' action='/save_central'>"
        "<input type='hidden' name='session' value='%.16s'>"
        "<div class='row2'>"
        "<div class='fg'><label>SSID Wi-Fi Principal</label>"
        "<input type='text' name='ssid' value='%.32s' required></div>"
        "<div class='fg'><label>Contraseña Wi-Fi Principal</label>"
        "<div class='pw-box'><input id='c_pw' type='password' name='password' placeholder='Dejar vacío para mantener'>"
        "<button type='button' class='eye' onclick=\"tog('c_pw',this)\">Ver</button></div></div></div>",
        active_web_session_token, ssid);
    httpd_resp_sendstr_chunk(request, chunk);

    snprintf(
        chunk, sizeof(chunk),
        "<div class='fg'><label>Token de Acceso ThingsBoard (Nodo Central)</label>"
        "<input type='text' name='token' value='%.39s' required></div>"
        "<div class='row2'>"
        "<div class='fg'><label>Nombre SoftAP Emergencia</label>"
        "<input type='text' name='ap_ssid' value='%.32s' required></div>"
        "<div class='fg'><label>Contraseña SoftAP (mín. 8 caracteres)</label>"
        "<div class='pw-box'><input id='ap_pw' type='password' name='ap_password' placeholder='Dejar vacío para mantener'>"
        "<button type='button' class='eye' onclick=\"tog('ap_pw',this)\">Ver</button></div></div></div>",
        thingsboard_device_token, access_point_network_name);
    httpd_resp_sendstr_chunk(request, chunk);

    httpd_resp_sendstr_chunk(
        request,
        "<div class='fg'><label>Nuevo PIN del Cuidador (opcional)</label>"
        "<div class='pw-box'><input id='np_pw' type='password' name='new_pin' inputmode='numeric' placeholder='Dejar vacío para mantener el PIN actual'>"
        "<button type='button' class='eye' onclick=\"tog('np_pw',this)\">Ver</button></div></div>"
        "<button type='submit' class='btn'>Guardar y Reiniciar Nodo Central</button>"
        "</form></div>");

    httpd_resp_sendstr_chunk(
        request,
        "<div class='card'><h2>2. Cola de Credenciales para Nodos Dormidos</h2>"
        "<p class='sub'>Programa nuevas credenciales para los nodos satélites en Deep Sleep. "
        "En cuanto despierten y contacten con el Nodo Central, recibirán los nuevos datos automáticamente.</p>");

    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        snprintf(chunk, sizeof(chunk),
                 "<div class='node-box'>"
                 "<div class='node-hdr'>"
                 "<span class='node-title'>%.19s</span>"
                 "<span class='pill %s'>%s</span></div>"
                 "<form method='POST' action='/save_satellite'>"
                 "<input type='hidden' name='session' value='%.16s'>"
                 "<input type='hidden' name='node_id' value='%.19s'>",
                 satellite_entries[i].node_id, satellite_entries[i].pending ? "pill-pend" : "pill-ok",
                 satellite_entries[i].pending ? "PENDIENTE DE DESCARGA" : "SINCRONIZADO",
                 active_web_session_token, satellite_entries[i].node_id);
        httpd_resp_sendstr_chunk(request, chunk);

        snprintf(
            chunk, sizeof(chunk),
            "<div class='row2'>"
            "<div class='fg'><label>Nuevo SSID Wi-Fi</label>"
            "<input type='text' name='sat_ssid' value='%.32s' placeholder='Red Wi-Fi destino'></div>"
            "<div class='fg'><label>Nueva Contraseña Wi-Fi</label>"
            "<input type='text' name='sat_password' value='%.64s' placeholder='Contraseña Wi-Fi'></div></div>",
            satellite_entries[i].ssid, satellite_entries[i].password);
        httpd_resp_sendstr_chunk(request, chunk);

        snprintf(
            chunk, sizeof(chunk),
            "<div class='fg'><label>Token ThingsBoard del Nodo</label>"
            "<input type='text' name='sat_token' value='%.39s' placeholder='Token del dispositivo'></div>"
            "<button type='submit' class='btn btn-teal'>Encolar Actualización para %.19s</button>"
            "</form></div>",
            satellite_entries[i].token, satellite_entries[i].node_id);
        httpd_resp_sendstr_chunk(request, chunk);
    }

    {
        char satellite_key[SATELLITE_KEY_LENGTH + 1] = {0};
        read_satellite_key(satellite_key, sizeof(satellite_key));
        snprintf(
            chunk, sizeof(chunk),
            "<div class='node-box'><div class='node-title'>Clave de nodos (buz&oacute;n de credenciales)</div>"
            "<p>Cada nodo la necesita (se la das por Bluetooth: <code>PIN;SATKEY:clave</code>): "
            "<b>%.16s</b></p>"
            "<p>Web de gesti&oacute;n externa: <a href='/app'>/app</a></p></div>",
            satellite_key);
        httpd_resp_sendstr_chunk(request, chunk);
    }

    httpd_resp_sendstr_chunk(request, "</div></div>" VWRM_WEB_PAGE_FOOTER);
    return httpd_resp_sendstr_chunk(request, NULL);
}

static esp_err_t handle_save_central_request(httpd_req_t *request) {
    char request_body[768];
    if (!receive_request_body(request, request_body, sizeof(request_body))) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Solicitud invalida");
        return ESP_FAIL;
    }

    char session_token[32] = {0};
    extract_form_field(request_body, "session", session_token, sizeof(session_token));
    if (!validate_web_session_token(session_token)) {
        return send_mobile_safe_redirect(request, "/?err=2");
    }

    char new_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char new_network_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    char new_token[MAXIMUM_TOKEN_LENGTH] = {0};
    char new_access_point_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char new_access_point_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    char new_pin[MAXIMUM_PIN_LENGTH] = {0};

    extract_form_field(request_body, "ssid", new_network_name, sizeof(new_network_name));
    extract_form_field(request_body, "password", new_network_password, sizeof(new_network_password));
    extract_form_field(request_body, "token", new_token, sizeof(new_token));
    extract_form_field(request_body, "ap_ssid", new_access_point_name, sizeof(new_access_point_name));
    extract_form_field(request_body, "ap_password", new_access_point_password,
                       sizeof(new_access_point_password));
    extract_form_field(request_body, "new_pin", new_pin, sizeof(new_pin));

    trim_whitespace(new_pin);

    char existing_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char existing_network_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    read_stored_configuration(existing_network_name, existing_network_password, NULL, NULL);

    const char *selected_network_name =
        (strlen(new_network_name) > 0) ? new_network_name : existing_network_name;
    const char *selected_network_password =
        (strlen(new_network_password) > 0) ? new_network_password : existing_network_password;

    write_stored_configuration(selected_network_name, selected_network_password,
                               (strlen(new_token) > 0) ? new_token : NULL,
                               (strlen(new_pin) > 0) ? new_pin : NULL);

    if (strlen(new_access_point_name) > 0 || strlen(new_access_point_password) >= 8) {
        write_access_point_configuration(new_access_point_name, new_access_point_password);
    }

    send_common_page_head(request, "Reiniciando Nodo Central...");
    httpd_resp_sendstr_chunk(
        request,
        "<div style='max-width:440px;margin:40px auto'>"
        "<div class='card' style='text-align:center'>"
        "<h2>Configuración Guardada</h2>"
        "<p class='sub' style='margin-top:10px'>El Nodo Central se está reiniciando para aplicar los nuevos parámetros de red.</p>"
        "<a href='/' class='btn' style='margin-top:10px'>Volver al Inicio</a>"
        "</div></div></div>" VWRM_WEB_PAGE_FOOTER);
    httpd_resp_sendstr_chunk(request, NULL);

    xTaskCreate(delayed_restart_task, "web_restart_task", 2048, NULL, 5, NULL);
    return ESP_OK;
}

static esp_err_t handle_save_satellite_request(httpd_req_t *request) {
    char request_body[512];
    if (!receive_request_body(request, request_body, sizeof(request_body))) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Solicitud invalida");
        return ESP_FAIL;
    }

    char session_token[32] = {0};
    extract_form_field(request_body, "session", session_token, sizeof(session_token));
    if (!validate_web_session_token(session_token)) {
        return send_mobile_safe_redirect(request, "/?err=2");
    }

    char node_id[24] = {0};
    char satellite_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char satellite_password[MAXIMUM_PASSWORD_LENGTH] = {0};
    char satellite_device_token[MAXIMUM_TOKEN_LENGTH] = {0};

    extract_form_field(request_body, "node_id", node_id, sizeof(node_id));
    extract_form_field(request_body, "sat_ssid", satellite_network_name, sizeof(satellite_network_name));
    extract_form_field(request_body, "sat_password", satellite_password, sizeof(satellite_password));
    extract_form_field(request_body, "sat_token", satellite_device_token, sizeof(satellite_device_token));

    queue_satellite_credentials(node_id, satellite_network_name, satellite_password, satellite_device_token);

    char redirect_url[64];
    snprintf(redirect_url, sizeof(redirect_url), "/panel?s=%.16s&ok=sat", session_token);
    return send_mobile_safe_redirect(request, redirect_url);
}

#define LOGIN_MAX_FAILURES 5
#define LOGIN_LOCK_MICROSECONDS (60ULL * 1000000ULL)

static uint8_t api_login_failures = 0;
static int64_t api_login_locked_until_microseconds = 0;

static void add_cors_headers(httpd_req_t *request) {
    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Headers", "Content-Type, X-Session, X-Sat-Key");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
}

static esp_err_t send_json_response(httpd_req_t *request, const char *status, cJSON *object) {
    char *text = cJSON_PrintUnformatted(object);
    cJSON_Delete(object);
    if (text == NULL) {
        return httpd_resp_send_500(request);
    }
    add_cors_headers(request);
    if (status != NULL) {
        httpd_resp_set_status(request, status);
    }
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Connection", "close");
    esp_err_t result = httpd_resp_send(request, text, HTTPD_RESP_USE_STRLEN);
    cJSON_free(text);
    return result;
}

static esp_err_t send_json_error(httpd_req_t *request, const char *status, const char *message) {
    cJSON *object = cJSON_CreateObject();
    cJSON_AddStringToObject(object, "error", message);
    return send_json_response(request, status, object);
}

static bool constant_time_equals(const char *first_text, const char *second_text) {
    size_t first_text_length = strlen(first_text);
    size_t second_text_length = strlen(second_text);
    unsigned char difference_mask = (unsigned char)(first_text_length ^ second_text_length);
    for (size_t i = 0; i < first_text_length && i < second_text_length; i++) {
        difference_mask |= (unsigned char)(first_text[i] ^ second_text[i]);
    }
    return difference_mask == 0;
}

static bool request_has_valid_satellite_key(httpd_req_t *request) {
    char sent_key[40] = {0};
    char stored_key[SATELLITE_KEY_LENGTH + 1] = {0};

    if (httpd_req_get_hdr_value_str(request, "X-Sat-Key", sent_key, sizeof(sent_key)) != ESP_OK) {
        return false;
    }
    if (!read_satellite_key(stored_key, sizeof(stored_key))) {
        return false;
    }
    return constant_time_equals(sent_key, stored_key);
}

static bool request_has_valid_session(httpd_req_t *request) {
    char session[24] = {0};

    if (httpd_req_get_hdr_value_str(request, "X-Session", session, sizeof(session)) != ESP_OK) {
        return false;
    }
    return validate_web_session_token(session);
}

static esp_err_t handle_api_options(httpd_req_t *request) {
    add_cors_headers(request);
    httpd_resp_set_status(request, "204 No Content");
    return httpd_resp_send(request, NULL, 0);
}

static esp_err_t handle_get_satellite_credentials(httpd_req_t *request) {
    char query[64] = {0};
    char node_parameter[24] = {0};

    if (!request_has_valid_satellite_key(request)) {
        return send_json_error(request, "401 Unauthorized", "clave de nodo incorrecta");
    }

    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "nodo", node_parameter, sizeof(node_parameter)) != ESP_OK) {
        return send_json_error(request, "400 Bad Request", "falta ?nodo=");
    }

    satellite_credentials_entry_t entry;
    if (!read_satellite_credentials(node_parameter, &entry, false)) {
        return send_json_error(request, "404 Not Found", "nodo no reconocido");
    }

    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddBoolToObject(formatted_response, "pending", entry.pending);
    cJSON_AddStringToObject(formatted_response, "nodo", entry.node_id);
    if (entry.pending) {
        cJSON_AddStringToObject(formatted_response, "ssid", entry.ssid);
        cJSON_AddStringToObject(formatted_response, "password", entry.password);
        cJSON_AddStringToObject(formatted_response, "token", entry.token);
    }
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_ack_satellite_credentials(httpd_req_t *request) {
    char query[64] = {0};
    char node_parameter[24] = {0};

    if (!request_has_valid_satellite_key(request)) {
        return send_json_error(request, "401 Unauthorized", "clave de nodo incorrecta");
    }
    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "nodo", node_parameter, sizeof(node_parameter)) != ESP_OK) {
        return send_json_error(request, "400 Bad Request", "falta ?nodo=");
    }

    satellite_credentials_entry_t entry;
    if (!read_satellite_credentials(node_parameter, &entry, true)) {
        return send_json_error(request, "404 Not Found", "nodo no reconocido");
    }

    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddStringToObject(formatted_response, "status", "ok");
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_api_login(httpd_req_t *request) {
    char body[96];
    if (!receive_request_body(request, body, sizeof(body))) {
        return send_json_error(request, "400 Bad Request", "cuerpo invalido");
    }

    if (esp_timer_get_time() < api_login_locked_until_microseconds) {
        return send_json_error(request, "429 Too Many Requests", "demasiados intentos, espera 1 minuto");
    }

    cJSON *root = cJSON_Parse(body);
    cJSON *pin = (root != NULL) ? cJSON_GetObjectItem(root, "pin") : NULL;
    bool operation_succeeded = cJSON_IsString(pin) && verify_caregiver_pin(pin->valuestring);
    cJSON_Delete(root);

    if (!operation_succeeded) {
        if (++api_login_failures >= LOGIN_MAX_FAILURES) {
            api_login_failures = 0;
            api_login_locked_until_microseconds = esp_timer_get_time() + LOGIN_LOCK_MICROSECONDS;
        }
        return send_json_error(request, "401 Unauthorized", "PIN incorrecto");
    }

    api_login_failures = 0;
    generate_web_session_token();

    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddStringToObject(formatted_response, "token", active_web_session_token);
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_api_get_nodes(httpd_req_t *request) {
    if (!request_has_valid_session(request)) {
        return send_json_error(request, "401 Unauthorized", "sesion no valida");
    }

    satellite_credentials_entry_t entries[MAXIMUM_SATELLITE_NODES];
    read_all_satellite_entries(entries);

    cJSON *list = cJSON_CreateArray();
    for (int i = 0; i < MAXIMUM_SATELLITE_NODES; i++) {
        if (entries[i].node_id[0] == '\0')
            continue;
        cJSON *item = cJSON_CreateObject();
        cJSON_AddStringToObject(item, "nodo", entries[i].node_id);
        cJSON_AddBoolToObject(item, "pending", entries[i].pending);
        cJSON_AddStringToObject(item, "ssid", entries[i].ssid);
        cJSON_AddItemToArray(list, item);
    }
    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddItemToObject(formatted_response, "nodos", list);
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_api_post_nodes(httpd_req_t *request) {
    char body[384];

    if (!request_has_valid_session(request)) {
        return send_json_error(request, "401 Unauthorized", "sesion no valida");
    }
    if (!receive_request_body(request, body, sizeof(body))) {
        return send_json_error(request, "400 Bad Request", "cuerpo invalido");
    }

    cJSON *root = cJSON_Parse(body);
    cJSON *node = (root != NULL) ? cJSON_GetObjectItem(root, "nodo") : NULL;
    cJSON *ssid = (root != NULL) ? cJSON_GetObjectItem(root, "ssid") : NULL;
    cJSON *password = (root != NULL) ? cJSON_GetObjectItem(root, "password") : NULL;
    cJSON *token = (root != NULL) ? cJSON_GetObjectItem(root, "token") : NULL;

    bool operation_succeeded =
        cJSON_IsString(node) &&
        queue_satellite_credentials(node->valuestring, cJSON_IsString(ssid) ? ssid->valuestring : NULL,
                                    cJSON_IsString(password) ? password->valuestring : NULL,
                                    cJSON_IsString(token) ? token->valuestring : NULL);
    cJSON_Delete(root);

    if (!operation_succeeded) {
        return send_json_error(request, "400 Bad Request", "nodo desconocido o datos invalidos");
    }
    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddStringToObject(formatted_response, "status", "encolado");
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_satellite_key_request(httpd_req_t *request) {
    char key[SATELLITE_KEY_LENGTH + 1] = {0};

    if (!request_has_valid_session(request)) {
        return send_json_error(request, "401 Unauthorized", "sesion no valida");
    }
    read_satellite_key(key, sizeof(key));

    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddStringToObject(formatted_response, "key", key);
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_api_put_web(httpd_req_t *request) {
    if (!request_has_valid_session(request)) {
        return send_json_error(request, "401 Unauthorized", "sesion no valida");
    }
    if (request->content_len <= 0 || request->content_len > MAXIMUM_WEB_APPLICATION_BYTES) {
        return send_json_error(request, "413 Payload Too Large", "maximo 40 KB");
    }

    FILE *file = fopen(WEB_APP_FILE_PATH, "w");
    if (file == NULL) {
        return send_json_error(request, "500 Internal Server Error", "no se puede escribir en SPIFFS");
    }

    char chunk[512];
    int remaining = request->content_len;
    bool operation_succeeded = true;
    while (remaining > 0) {
        int received =
            httpd_req_recv(request, chunk, remaining < (int)sizeof(chunk) ? remaining : (int)sizeof(chunk));
        if (received == HTTPD_SOCK_ERR_TIMEOUT)
            continue;
        if (received <= 0 || fwrite(chunk, 1, received, file) != (size_t)received) {
            operation_succeeded = false;
            break;
        }
        remaining -= received;
    }
    fclose(file);

    if (!operation_succeeded) {
        remove(WEB_APP_FILE_PATH);
        return send_json_error(request, "500 Internal Server Error", "subida interrumpida");
    }
    cJSON *formatted_response = cJSON_CreateObject();
    cJSON_AddStringToObject(formatted_response, "status", "web actualizada");
    return send_json_response(request, NULL, formatted_response);
}

static esp_err_t handle_app_page(httpd_req_t *request) {
    FILE *file = fopen(WEB_APP_FILE_PATH, "r");
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Connection", "close");

    if (file == NULL) {
        return httpd_resp_sendstr(
            request,
            "<meta charset='utf-8'><body style='font-family:sans-serif;padding:20px'>"
            "<h3>Sin web de gesti&oacute;n</h3><p>Sube <b>web.html</b> con "
            "<code>PUT /api/web</code> (cabecera X-Session) o usa el panel cl&aacute;sico en /.</p></body>");
    }

    char chunk[512];
    size_t read_bytes;
    while ((read_bytes = fread(chunk, 1, sizeof(chunk), file)) > 0) {
        if (httpd_resp_send_chunk(request, chunk, read_bytes) != ESP_OK) {
            fclose(file);
            return ESP_FAIL;
        }
    }
    fclose(file);
    return httpd_resp_send_chunk(request, NULL, 0);
}

static esp_err_t handle_get_display_state(httpd_req_t *request) {
    char response_json[128];
    snprintf(response_json, sizeof(response_json), "{\"reposo_oled\":%s,\"estado_oled\":\"%s\"}",
             display_is_night_sleep_active() ? "true" : "false", display_get_state_string());

    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Connection", "close");
    return httpd_resp_send(request, response_json, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t handle_satellite_telemetry_post(httpd_req_t *request) {
    char body[384];

    if (!request_has_valid_satellite_key(request)) {
        return send_json_error(request, "401 Unauthorized", "clave de nodo incorrecta");
    }

    if (!receive_request_body(request, body, sizeof(body))) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Payload invalido");
        return ESP_FAIL;
    }

    cJSON *root = cJSON_Parse(body);
    if (root == NULL) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "JSON mal formado");
        return ESP_FAIL;
    }

    cJSON *node_item = cJSON_GetObjectItem(root, "nodo");
    cJSON *data_item = cJSON_GetObjectItem(root, "datos");
    cJSON *alert_item = cJSON_GetObjectItem(root, "alerta");
    cJSON *timestamp_item = cJSON_GetObjectItem(root, "ts");

    if (!cJSON_IsString(node_item) || !cJSON_IsObject(data_item)) {
        cJSON_Delete(root);
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Faltan campos nodo/datos");
        return ESP_FAIL;
    }

    char normalized_node[20];
    if (!normalize_node_identifier(node_item->valuestring, normalized_node, sizeof(normalized_node))) {
        strncpy(normalized_node, node_item->valuestring, sizeof(normalized_node) - 1);
        normalized_node[sizeof(normalized_node) - 1] = '\0';
    }

    if (cJSON_IsString(alert_item) && strlen(alert_item->valuestring) > 0) {
        display_trigger_satellite_alert(normalized_node, alert_item->valuestring, 30000);
    } else {
        display_trigger_satellite_alert(normalized_node, normalized_node, 15000);
    }

    int64_t epoch_milliseconds =
        (timestamp_item && cJSON_IsNumber(timestamp_item)) ? (int64_t)timestamp_item->valuedouble : 0;
    char *data_text = cJSON_PrintUnformatted(data_item);
    cJSON_Delete(root);

    if (data_text != NULL) {
        mqtt_enqueue_satellite_telemetry(normalized_node, data_text, epoch_milliseconds);
        cJSON_free(data_text);
    }

    char response_json[128];
    snprintf(response_json, sizeof(response_json),
             "{\"status\":\"ok\",\"reposo_oled\":%s,\"estado_oled\":\"%s\"}",
             display_is_night_sleep_active() ? "true" : "false", display_get_state_string());

    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Connection", "close");
    return httpd_resp_send(request, response_json, HTTPD_RESP_USE_STRLEN);
}

static void discovery_responder_task(void *parameter) {
    int udp_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (udp_socket < 0) {
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_port = htons(4210);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(udp_socket, (struct sockaddr *)&local, sizeof(local)) < 0) {
        close(udp_socket);
        vTaskDelete(NULL);
        return;
    }

    while (1) {
        char message[24] = {0};
        struct sockaddr_in origin;
        socklen_t origin_length = sizeof(origin);
        int received =
            recvfrom(udp_socket, message, sizeof(message) - 1, 0, (struct sockaddr *)&origin, &origin_length);

        if (received >= 11 && strncmp(message, "VWRM_BUZON?", 11) == 0) {
            sendto(udp_socket, "VWRM_CENTRAL", 12, 0, (struct sockaddr *)&origin, origin_length);
        }
    }
}

static void start_configuration_web_server(void) {
    if (configuration_web_server != NULL) {
        return;
    }

    httpd_config_t server_configuration = HTTPD_DEFAULT_CONFIG();
    server_configuration.stack_size = 8192;
    server_configuration.max_uri_handlers = 32;
    server_configuration.uri_match_fn = httpd_uri_match_wildcard;
    server_configuration.lru_purge_enable = true;

    if (httpd_start(&configuration_web_server, &server_configuration) == ESP_OK) {
        httpd_uri_t login_get_route = {.uri = "/", .method = HTTP_GET, .handler = handle_login_page_request};
        httpd_uri_t login_post_route = {
            .uri = "/login", .method = HTTP_POST, .handler = handle_login_post_request};
        httpd_uri_t panel_get_route = {
            .uri = "/panel", .method = HTTP_GET, .handler = handle_panel_page_request};
        httpd_uri_t save_central_route = {
            .uri = "/save_central", .method = HTTP_POST, .handler = handle_save_central_request};
        httpd_uri_t save_satellite_route = {
            .uri = "/save_satellite", .method = HTTP_POST, .handler = handle_save_satellite_request};
        httpd_uri_t network_status_route = {
            .uri = "/api/network_status", .method = HTTP_GET, .handler = handle_network_status_json};
        httpd_uri_t get_credentials_endpoint = {
            .uri = "/api/credentials", .method = HTTP_GET, .handler = handle_get_satellite_credentials};
        httpd_uri_t display_state_route = {
            .uri = "/api/display_state", .method = HTTP_GET, .handler = handle_get_display_state};
        httpd_uri_t post_telemetry_route = {.uri = "/api/satellite/telemetry",
                                            .method = HTTP_POST,
                                            .handler = handle_satellite_telemetry_post};

        httpd_register_uri_handler(configuration_web_server, &login_get_route);
        httpd_register_uri_handler(configuration_web_server, &login_post_route);
        httpd_register_uri_handler(configuration_web_server, &panel_get_route);
        httpd_register_uri_handler(configuration_web_server, &save_central_route);
        httpd_register_uri_handler(configuration_web_server, &save_satellite_route);
        httpd_register_uri_handler(configuration_web_server, &network_status_route);
        httpd_register_uri_handler(configuration_web_server, &get_credentials_endpoint);
        httpd_register_uri_handler(configuration_web_server, &display_state_route);
        httpd_register_uri_handler(configuration_web_server, &post_telemetry_route);

        httpd_uri_t ack_route = {
            .uri = "/api/credentials/ack", .method = HTTP_POST, .handler = handle_ack_satellite_credentials};
        httpd_uri_t logo_route = {.uri = "/logo.png", .method = HTTP_GET, .handler = handle_logo_request};
        httpd_register_uri_handler(configuration_web_server, &logo_route);
        httpd_uri_t api_login_route = {.uri = "/api/login", .method = HTTP_POST, .handler = handle_api_login};
        httpd_uri_t api_nodes_get_route = {
            .uri = "/api/nodes", .method = HTTP_GET, .handler = handle_api_get_nodes};
        httpd_uri_t api_nodes_post_route = {
            .uri = "/api/nodes", .method = HTTP_POST, .handler = handle_api_post_nodes};
        httpd_uri_t satellite_key_endpoint = {
            .uri = "/api/satkey", .method = HTTP_GET, .handler = handle_satellite_key_request};
        httpd_uri_t api_web_route = {.uri = "/api/web", .method = HTTP_PUT, .handler = handle_api_put_web};
        httpd_uri_t app_route = {.uri = "/app", .method = HTTP_GET, .handler = handle_app_page};
        httpd_uri_t api_options_route = {
            .uri = "/api/*", .method = HTTP_OPTIONS, .handler = handle_api_options};

        httpd_register_uri_handler(configuration_web_server, &ack_route);
        httpd_register_uri_handler(configuration_web_server, &api_login_route);
        httpd_register_uri_handler(configuration_web_server, &api_nodes_get_route);
        httpd_register_uri_handler(configuration_web_server, &api_nodes_post_route);
        httpd_register_uri_handler(configuration_web_server, &satellite_key_endpoint);
        httpd_register_uri_handler(configuration_web_server, &api_web_route);
        httpd_register_uri_handler(configuration_web_server, &app_route);
        httpd_register_uri_handler(configuration_web_server, &api_options_route);

        xTaskCreate(discovery_responder_task, "discovery_task", 3072, NULL, 4, NULL);
        ESP_LOGI(LOG_SOURCE, "Portal Web seguro activo en http://192.168.4.1");
    }
}

static void configure_software_access_point_interface(void) {
    char access_point_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char access_point_password_value[MAXIMUM_PASSWORD_LENGTH] = {0};
    read_access_point_configuration(access_point_network_name, access_point_password_value);

    size_t password_length = strlen(access_point_password_value);
    if (password_length < 8 || password_length > 63) {
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        access_point_active = false;
        ESP_LOGI(LOG_SOURCE, "SoftAP desactivado hasta recibir una clave WPA2");
        return;
    }

    wifi_config_t access_point_configuration = {0};
    size_t ssid_length = strlen(access_point_network_name);
    memcpy(access_point_configuration.ap.ssid, access_point_network_name, ssid_length);
    access_point_configuration.ap.ssid_len = ssid_length;
    strncpy((char *)access_point_configuration.ap.password, access_point_password_value,
            sizeof(access_point_configuration.ap.password) - 1);
    access_point_configuration.ap.channel = FALLBACK_ACCESS_POINT_CHANNEL;
    access_point_configuration.ap.max_connection = FALLBACK_ACCESS_POINT_MAXIMUM_CONNECTIONS;
    access_point_configuration.ap.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &access_point_configuration));
    access_point_active = true;
    ESP_LOGI(LOG_SOURCE, "SoftAP '%s' activo en modo hibrido WIFI_MODE_APSTA (192.168.4.1)",
             access_point_network_name);
}

static void reconnect_timer_callback(void *argument) {
    ESP_LOGI(LOG_SOURCE, "Reintento periodico de conexion a la red WiFi general...");
    connection_attempts = 0;
    esp_wifi_connect();
}

static void time_synchronization_task(void *parameter) {
    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        time_t current_time = 0;
        struct tm time_information = {0};
        time(&current_time);
        localtime_r(&current_time, &time_information);

        if (time_information.tm_year < (2024 - 1900)) {
            ESP_LOGI(LOG_SOURCE, "Sincronizando hora por SNTP con pool.ntp.org...");

            if (!esp_sntp_enabled()) {
                esp_sntp_setoperatingmode(SNTP_OPMODE_POLL);
                esp_sntp_setservername(0, "pool.ntp.org");
                esp_sntp_init();
            }

            int retry_count = 0;
            while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry_count < 15) {
                vTaskDelay(pdMS_TO_TICKS(1000));
            }

            time(&current_time);
            localtime_r(&current_time, &time_information);
            ESP_LOGI(LOG_SOURCE, "Hora sincronizada: %02d/%02d/%04d %02d:%02d:%02d", time_information.tm_mday,
                     time_information.tm_mon + 1, time_information.tm_year + 1900, time_information.tm_hour,
                     time_information.tm_min, time_information.tm_sec);
        }

        if (!mqtt_started) {
            mqtt_started = true;
            mqtt_start_thingsboard();
        } else {
            mqtt_publish_telemetry_immediately();
        }
    }
}

void wifi_initialize(void) {
    wifi_init_config_t initialization_configuration = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&initialization_configuration));

    if (reconnect_timer == NULL) {
        esp_timer_create_args_t timer_arguments = {.callback = reconnect_timer_callback,
                                                   .name = "wifi_reconnect_timer"};
        ESP_ERROR_CHECK(esp_timer_create(&timer_arguments, &reconnect_timer));
    }

    if (time_synchronization_task_handle == NULL) {
        xTaskCreate(time_synchronization_task, "time_sync_task", 3072, NULL, 5,
                    &time_synchronization_task_handle);
    }
}

void wifi_configure_station(void) {
    configure_software_access_point_interface();
}

void wifi_start(void) {
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    start_configuration_web_server();
}

void wifi_set_station_credentials(const char *network_name, const char *network_password) {
    wifi_config_t wireless_configuration = {0};

    strncpy((char *)wireless_configuration.sta.ssid, network_name,
            sizeof(wireless_configuration.sta.ssid) - 1);
    strncpy((char *)wireless_configuration.sta.password, network_password,
            sizeof(wireless_configuration.sta.password) - 1);

    wireless_configuration.sta.threshold.authmode =
        (strlen(network_password) > 0) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    wireless_configuration.sta.pmf_cfg.capable = true;
    wireless_configuration.sta.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wireless_configuration));
}

void wifi_start_with_saved_configuration(void) {
    bluetooth_server_initialize();
    wifi_configure_station();

    char saved_network_name[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
    char saved_network_password[MAXIMUM_PASSWORD_LENGTH] = {0};

    if (read_stored_configuration(saved_network_name, saved_network_password, NULL, NULL) &&
        strlen(saved_network_name) > 0) {
        ESP_LOGI(LOG_SOURCE, "Conectando a red WiFi principal: '%s'", saved_network_name);
        wifi_set_station_credentials(saved_network_name, saved_network_password);
        wifi_start();
    } else {
        ESP_LOGW(LOG_SOURCE, "Sin WiFi principal. Introduzca las credenciales por Bluetooth");
        power_monitor_set_software_battery_mode(true);
        wifi_start();
    }
}

static void handle_wireless_event(void *argument, esp_event_base_t event_base, int32_t event_identifier,
                                  void *event_data) {
    if (event_base == WIFI_EVENT) {
        if (event_identifier == WIFI_EVENT_STA_START) {
            char saved_ssid[MAXIMUM_NETWORK_NAME_LENGTH] = {0};
            if (read_stored_configuration(saved_ssid, NULL, NULL, NULL) && strlen(saved_ssid) > 0) {
                connection_attempts = 0;
                esp_wifi_connect();
            }

        } else if (event_identifier == WIFI_EVENT_STA_DISCONNECTED) {
            station_connected = false;
            wifi_event_sta_disconnected_t *disconnected_event = (wifi_event_sta_disconnected_t *)event_data;

            if (connection_attempts < MAXIMUM_CONNECTION_ATTEMPTS) {
                connection_attempts++;
                ESP_LOGW(LOG_SOURCE, "WiFi desconectado (motivo %d). Reintento %d/%d...",
                         disconnected_event->reason, connection_attempts, MAXIMUM_CONNECTION_ATTEMPTS);
                esp_wifi_connect();
            } else {
                ESP_LOGW(
                    LOG_SOURCE,
                    "Caida de WiFi confirmada. Activando modo bateria por software y manteniendo SoftAP.");
                power_monitor_set_software_battery_mode(true);

                if (reconnect_timer != NULL && !esp_timer_is_active(reconnect_timer)) {
                    esp_timer_start_once(reconnect_timer, RECONNECT_DELAY_MICROSECONDS);
                }
            }

        } else if (event_identifier == WIFI_EVENT_AP_STACONNECTED) {
            wifi_event_ap_staconnected_t *station_event = (wifi_event_ap_staconnected_t *)event_data;
            ESP_LOGI(LOG_SOURCE, "Nodo satelite conectado al SoftAP (" MACSTR ")",
                     MAC2STR(station_event->mac));

        } else if (event_identifier == WIFI_EVENT_AP_STADISCONNECTED) {
            wifi_event_ap_stadisconnected_t *station_event = (wifi_event_ap_stadisconnected_t *)event_data;
            ESP_LOGI(LOG_SOURCE, "Nodo satelite desconectado del SoftAP (" MACSTR ")",
                     MAC2STR(station_event->mac));
        }

    } else if (event_base == IP_EVENT && event_identifier == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *address_event = (ip_event_got_ip_t *)event_data;
        station_connected = true;
        connection_attempts = 0;

        if (reconnect_timer != NULL && esp_timer_is_active(reconnect_timer)) {
            esp_timer_stop(reconnect_timer);
        }

        power_monitor_set_software_battery_mode(false);
        ESP_LOGI(LOG_SOURCE, "WiFi recuperado. IP: " IPSTR, IP2STR(&address_event->ip_info.ip));

        if (time_synchronization_task_handle != NULL) {
            xTaskNotifyGive(time_synchronization_task_handle);
        }
    }
}

void wifi_register_event_handler(void) {
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, handle_wireless_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, handle_wireless_event, NULL));
}

bool wifi_is_connected(void) {
    return station_connected;
}

bool wifi_is_access_point_active(void) {
    return access_point_active;
}

bool wifi_get_connection_info(char *network_name_output, size_t buffer_capacity,
                              int8_t *signal_strength_output) {
    if (!station_connected) {
        if (network_name_output != NULL && buffer_capacity > 0) {
            strncpy(network_name_output, "Desconectado", buffer_capacity - 1);
            network_name_output[buffer_capacity - 1] = '\0';
        }
        if (signal_strength_output != NULL) {
            *signal_strength_output = 0;
        }
        return false;
    }

    wifi_ap_record_t access_point_information;
    if (esp_wifi_sta_get_ap_info(&access_point_information) == ESP_OK) {
        if (network_name_output != NULL && buffer_capacity > 0) {
            strncpy(network_name_output, (const char *)access_point_information.ssid, buffer_capacity - 1);
            network_name_output[buffer_capacity - 1] = '\0';
        }
        if (signal_strength_output != NULL) {
            *signal_strength_output = access_point_information.rssi;
        }
        return true;
    }

    return false;
}
