#pragma once
#include "clock_face.h"

void wifi_server_init();
void wifi_server_loop();

// Clock state — read by main.cpp loop
extern bool        g_clock_enabled;
extern ClockStyle  g_clock_style;
extern time_t      g_base_time;
extern uint32_t    g_base_millis;
