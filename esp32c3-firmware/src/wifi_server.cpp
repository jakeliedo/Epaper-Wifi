#include "wifi_server.h"
#include "uart_bridge.h"
#include "renderer.h"
#include "clock_face.h"
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <time.h>

/* ── Clock state (extern in wifi_server.h) ─────────────────────────────── */
bool        g_clock_enabled = false;
ClockStyle  g_clock_style   = {0, 0, true, false, "", ""};  // layout, rotation, show_date, show_info, info, sub
time_t      g_base_time     = 0;
uint32_t    g_base_millis   = 0;

#define AP_SSID  "EPaper-Display"
#define AP_PASS  "12345678"
#define AP_IP    IPAddress(192, 168, 4, 1)

static WebServer server(80);

/* Base64 decode table */
static const uint8_t b64_table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int b64_decode(const char *src, size_t srcLen, uint8_t *dst, size_t dstMax)
{
    static uint8_t inv[256];
    static bool built = false;
    if (!built) {
        memset(inv, 255, sizeof(inv));
        for (int i = 0; i < 64; i++) inv[(uint8_t)b64_table[i]] = i;
        built = true;
    }

    size_t out = 0;
    for (size_t i = 0; i + 3 < srcLen && out + 3 <= dstMax; i += 4) {
        uint8_t a = inv[(uint8_t)src[i]];
        uint8_t b = inv[(uint8_t)src[i+1]];
        uint8_t c = inv[(uint8_t)src[i+2]];
        uint8_t d = inv[(uint8_t)src[i+3]];
        if (a == 255 || b == 255) break;
        dst[out++] = (a << 2) | (b >> 4);
        if (c != 255) dst[out++] = (b << 4) | (c >> 2);
        if (d != 255) dst[out++] = (c << 6) | d;
    }
    return out;
}

/* POST /update — body: {"bitmap":"<base64 of 3813 bytes>"} */
static void handle_update()
{
    if (!server.hasArg("plain")) {
        server.send(400, "text/plain", "No body");
        return;
    }

    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) {
        server.send(400, "text/plain", "JSON error");
        return;
    }

    const char *b64 = doc["bitmap"] | "";
    size_t b64Len = strlen(b64);

    static uint8_t bitmap[EPD_BUF_SIZE];
    int decoded = b64_decode(b64, b64Len, bitmap, sizeof(bitmap));

    if (!renderer_validate(bitmap, decoded)) {
        char msg[64];
        snprintf(msg, sizeof(msg), "Bad bitmap size: %d (expected %d)", decoded, EPD_BUF_SIZE);
        server.send(400, "text/plain", msg);
        return;
    }

    server.send(200, "text/plain", "OK");

    uart_bridge_clear();
    uart_bridge_send_frame(bitmap, EPD_BUF_SIZE);
    uart_bridge_refresh();
}

/* GET /status */
static void handle_status()
{
    JsonDocument doc;
    doc["status"]  = "idle";
    doc["width"]   = EPD_WIDTH;
    doc["height"]  = EPD_HEIGHT;
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

/* POST /settime — body: {"unix": 1234567890} */
static void handle_settime()
{
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "JSON error"); return; }
    long long unix_ts = doc["unix"] | 0LL;
    if (unix_ts <= 0) { server.send(400, "text/plain", "Bad unix timestamp"); return; }
    g_base_time   = (time_t)unix_ts;
    g_base_millis = millis();
    Serial.printf("[Clock] Time synced: %lld\n", (long long)g_base_time);
    server.send(200, "text/plain", "OK");
}

/* POST /clockmode — body: {"enabled":true,"layout":0,"show_date":true,"show_info":true,"info":"text"} */
static void handle_clockmode()
{
    if (!server.hasArg("plain")) { server.send(400, "text/plain", "No body"); return; }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain"))) { server.send(400, "text/plain", "JSON error"); return; }
    g_clock_enabled           = doc["enabled"]   | false;
    g_clock_style.layout      = doc["layout"]    | 0;
    g_clock_style.rotation    = doc["rotation"]  | 0;
    g_clock_style.show_date   = doc["show_date"] | true;
    g_clock_style.show_info   = doc["show_info"] | false;
    const char *info = doc["info"] | "";
    strncpy(g_clock_style.info_text, info, sizeof(g_clock_style.info_text) - 1);
    g_clock_style.info_text[sizeof(g_clock_style.info_text)-1] = 0;
    const char *sub = doc["sub"] | "";
    strncpy(g_clock_style.sub_text, sub, sizeof(g_clock_style.sub_text) - 1);
    g_clock_style.sub_text[sizeof(g_clock_style.sub_text)-1] = 0;
    Serial.printf("[Clock] Mode=%s layout=%d\n", g_clock_enabled ? "ON" : "OFF", g_clock_style.layout);
    server.send(200, "text/plain", "OK");
}

/* GET /clockmode — returns current clock state */
static void handle_clockmode_get()
{
    JsonDocument doc;
    doc["enabled"]   = g_clock_enabled;
    doc["layout"]    = g_clock_style.layout;
    doc["rotation"]  = g_clock_style.rotation;
    doc["show_date"] = g_clock_style.show_date;
    doc["show_info"] = g_clock_style.show_info;
    doc["info"]      = g_clock_style.info_text;
    doc["sub"]       = g_clock_style.sub_text;
    doc["synced"]    = (g_base_time > 0);
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

/* Serve static files from LittleFS */
static void handle_root()
{
    File f = LittleFS.open("/index.html", "r");
    if (!f) { server.send(404, "text/plain", "index.html not found"); return; }
    server.streamFile(f, "text/html");
    f.close();
}

static void handle_js()
{
    File f = LittleFS.open("/app.js", "r");
    if (!f) { server.send(404, "text/plain", "app.js not found"); return; }
    server.streamFile(f, "application/javascript");
    f.close();
}

static void handle_css()
{
    File f = LittleFS.open("/style.css", "r");
    if (!f) { server.send(404, "text/plain", "style.css not found"); return; }
    server.streamFile(f, "text/css");
    f.close();
}

void wifi_server_init()
{
    if (!LittleFS.begin(true))
        Serial.println("[WARN] LittleFS mount failed");

    WiFi.softAPConfig(AP_IP, AP_IP, IPAddress(255, 255, 255, 0));
    WiFi.softAP(AP_SSID, AP_PASS);
    Serial.printf("[WiFi] AP: %s  IP: %s\n", AP_SSID, AP_IP.toString().c_str());

    server.on("/",          HTTP_GET,  handle_root);
    server.on("/app.js",    HTTP_GET,  handle_js);
    server.on("/style.css", HTTP_GET,  handle_css);
    server.on("/update",    HTTP_POST, handle_update);
    server.on("/status",    HTTP_GET,  handle_status);
    server.on("/settime",   HTTP_POST, handle_settime);
    server.on("/clockmode", HTTP_POST, handle_clockmode);
    server.on("/clockmode", HTTP_GET,  handle_clockmode_get);
    server.begin();
    Serial.println("[HTTP] Server started on port 80");
}

void wifi_server_loop()
{
    server.handleClient();
}
