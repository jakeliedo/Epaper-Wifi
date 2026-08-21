#include <Arduino.h>
#include "uart_bridge.h"
#include "wifi_server.h"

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
}
