#pragma once
#include <Arduino.h>
#include "uart_bridge.h"  // EPD_BUF_SIZE

struct ClockStyle {
    uint8_t layout;       // portrait: 0=classic,1=minimal,2=banner,3=compact
                          // landscape: 0=classic,1=minimal,2=info_rail,3=banded,4=oversized
    uint8_t rotation;     // 0=portrait (122×250), 1=landscape (250×122 rotated 90° CW)
    bool    show_date;
    bool    show_info;
    char    info_text[40];
    char    sub_text[24]; // secondary info line (temp, solar term, etc.)
};

void clock_face_render(uint8_t *buf,
                       int hour, int min, int sec,
                       int year, int month, int day,
                       const ClockStyle &style);
