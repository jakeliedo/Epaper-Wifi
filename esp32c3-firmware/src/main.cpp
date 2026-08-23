#include <Arduino.h>
#include <time.h>
#include "uart_bridge.h"
#include "wifi_server.h"
#include "clock_face.h"

static int s_last_minute = -1;

static time_t current_time_est()
{
    if (g_base_time == 0) return 0;
    return g_base_time + (time_t)((millis() - g_base_millis) / 1000UL);
}

void setup()
{
    Serial.begin(115200);
    Serial.println("[Boot] Epaper-WiFi starting...");
    uart_bridge_init();
    wifi_server_init();
    Serial.println("[Boot] Ready. Connect phone to WiFi: EPaper-Display / 12345678");
    Serial.println("[Boot] Open browser: http://192.168.4.1");
}

void loop()
{
    wifi_server_loop();

    if (g_clock_enabled && g_base_time > 0) {
        time_t now = current_time_est();
        struct tm *t = gmtime(&now);
        if (t && t->tm_min != s_last_minute) {
            s_last_minute = t->tm_min;
            static uint8_t clock_buf[EPD_BUF_SIZE];
            memset(clock_buf, 0xFF, EPD_BUF_SIZE);   // all white
            clock_face_render(clock_buf,
                              t->tm_hour, t->tm_min, t->tm_sec,
                              t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
                              g_clock_style);
            uart_bridge_clear();
            uart_bridge_send_frame(clock_buf, EPD_BUF_SIZE);
            uart_bridge_refresh();
            Serial.printf("[Clock] Updated %02d:%02d\n", t->tm_hour, t->tm_min);
        }
    }
}
