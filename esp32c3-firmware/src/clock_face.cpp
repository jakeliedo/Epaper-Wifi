#include "clock_face.h"
#include <string.h>
#include <stdio.h>
#include <ctype.h>

/* ── Bitmap primitives (generic width) ─────────────────────────────────── */

static void set_pixel(uint8_t *buf, int W, int x, int y, bool black)
{
    if (x < 0 || x >= W || y < 0) return;
    int idx    = y * W + x;
    int byte_i = idx / 8;
    int bit_i  = 7 - (idx % 8);
    if (black) buf[byte_i] &= ~(1 << bit_i);
    else       buf[byte_i] |=  (1 << bit_i);
}

static void fill_rect(uint8_t *buf, int BW, int x, int y, int w, int h, bool black)
{
    for (int py = y; py < y + h; py++)
        for (int px = x; px < x + w; px++)
            set_pixel(buf, BW, px, py, black);
}

static void hline(uint8_t *buf, int BW, int x, int y, int w, bool black)
{
    fill_rect(buf, BW, x, y, w, 1, black);
}

/* ── 7-segment digit drawing ────────────────────────────────────────────
   Portrait  : W=20, H=76, T=5, G=1
   Landscape : W=18, H=72, T=4, G=1
   ─────────────────────────────────────────────────────────────────────── */

static const uint8_t SEG_TABLE[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66,
    0x6D, 0x7D, 0x07, 0x7F, 0x6F
};

// Segment with corner pixels cleared — gives a softer, cleaner look at e-ink resolution
static void draw_seg_h(uint8_t *buf, int BW, int x, int y, int w, int h)
{
    fill_rect(buf, BW, x, y, w, h, true);
    if (w > 2 && h > 1) {
        set_pixel(buf, BW, x,     y,     false);
        set_pixel(buf, BW, x+w-1, y,     false);
        set_pixel(buf, BW, x,     y+h-1, false);
        set_pixel(buf, BW, x+w-1, y+h-1, false);
    }
}

static void draw_seg_v(uint8_t *buf, int BW, int x, int y, int w, int h)
{
    fill_rect(buf, BW, x, y, w, h, true);
    if (w > 1 && h > 2) {
        set_pixel(buf, BW, x,     y,     false);
        set_pixel(buf, BW, x+w-1, y,     false);
        set_pixel(buf, BW, x,     y+h-1, false);
        set_pixel(buf, BW, x+w-1, y+h-1, false);
    }
}

static void draw_digit(uint8_t *buf, int BW, int x, int y, int d,
                       int DW, int DH, int T, int G)
{
    if (d < 0 || d > 9) return;
    uint8_t s = SEG_TABLE[d];
    if (s & 0x01) draw_seg_h(buf, BW, x+T+G, y,            DW-2*T-2*G, T);
    if (s & 0x02) draw_seg_v(buf, BW, x+DW-T, y+T+G,       T,           DH/2-T-2*G);
    if (s & 0x04) draw_seg_v(buf, BW, x+DW-T, y+DH/2+G,    T,           DH/2-T-2*G);
    if (s & 0x08) draw_seg_h(buf, BW, x+T+G, y+DH-T,       DW-2*T-2*G, T);
    if (s & 0x10) draw_seg_v(buf, BW, x,      y+DH/2+G,    T,           DH/2-T-2*G);
    if (s & 0x20) draw_seg_v(buf, BW, x,      y+T+G,       T,           DH/2-T-2*G);
    if (s & 0x40) draw_seg_h(buf, BW, x+T+G, y+DH/2-T/2,  DW-2*T-2*G, T);
}

static void draw_colon(uint8_t *buf, int BW, int x, int y, int DH, int S)
{
    fill_rect(buf, BW, x, y + DH/4 - S/2, S, S, true);
    fill_rect(buf, BW, x, y + 3*DH/4 - S/2, S, S, true);
}

static void draw_hhmm(uint8_t *buf, int BW, int h, int m, int dy,
                      int DW, int DH, int T, int G, int startX, int colW, int colS)
{
    draw_digit(buf, BW, startX,              dy, h/10, DW, DH, T, G);
    draw_digit(buf, BW, startX+DW+3,         dy, h%10, DW, DH, T, G);
    draw_colon(buf, BW, startX+2*DW+6,       dy, DH, colS);
    draw_digit(buf, BW, startX+2*DW+6+colW,  dy, m/10, DW, DH, T, G);
    draw_digit(buf, BW, startX+3*DW+9+colW,  dy, m%10, DW, DH, T, G);
}

/* ── 5×7 small font ─────────────────────────────────────────────────────
   Column-major, LSB = topmost pixel. ASCII 32–90.
   ─────────────────────────────────────────────────────────────────────── */
static const uint8_t FONT5X7[][5] = {
/* 32 */ {0x00,0x00,0x00,0x00,0x00}, /* 33 */ {0x00,0x00,0x5F,0x00,0x00},
/* 34 */ {0x00,0x07,0x00,0x07,0x00}, /* 35 */ {0x14,0x7F,0x14,0x7F,0x14},
/* 36 */ {0x24,0x2A,0x7F,0x2A,0x12}, /* 37 */ {0x23,0x13,0x08,0x64,0x62},
/* 38 */ {0x36,0x49,0x55,0x22,0x50}, /* 39 */ {0x00,0x05,0x03,0x00,0x00},
/* 40 */ {0x00,0x1C,0x22,0x41,0x00}, /* 41 */ {0x00,0x41,0x22,0x1C,0x00},
/* 42 */ {0x14,0x08,0x3E,0x08,0x14}, /* 43 */ {0x08,0x08,0x3E,0x08,0x08},
/* 44 */ {0x00,0x50,0x30,0x00,0x00}, /* 45 */ {0x08,0x08,0x08,0x08,0x08},
/* 46 */ {0x00,0x60,0x60,0x00,0x00}, /* 47 */ {0x20,0x10,0x08,0x04,0x02},
/* 48 */ {0x3E,0x51,0x49,0x45,0x3E}, /* 49 */ {0x00,0x42,0x7F,0x40,0x00},
/* 50 */ {0x72,0x49,0x49,0x49,0x46}, /* 51 */ {0x21,0x41,0x49,0x4D,0x33},
/* 52 */ {0x18,0x14,0x12,0x7F,0x10}, /* 53 */ {0x27,0x45,0x45,0x45,0x39},
/* 54 */ {0x3C,0x4A,0x49,0x49,0x30}, /* 55 */ {0x01,0x71,0x09,0x05,0x03},
/* 56 */ {0x36,0x49,0x49,0x49,0x36}, /* 57 */ {0x06,0x49,0x49,0x29,0x1E},
/* 58 */ {0x00,0x36,0x36,0x00,0x00}, /* 59 */ {0x00,0x56,0x36,0x00,0x00},
/* 60 */ {0x08,0x14,0x22,0x41,0x00}, /* 61 */ {0x14,0x14,0x14,0x14,0x14},
/* 62 */ {0x00,0x41,0x22,0x14,0x08}, /* 63 */ {0x02,0x01,0x51,0x09,0x06},
/* 64 */ {0x32,0x49,0x79,0x41,0x3E}, /* 65 */ {0x7E,0x11,0x11,0x11,0x7E},
/* 66 */ {0x7F,0x49,0x49,0x49,0x36}, /* 67 */ {0x3E,0x41,0x41,0x41,0x22},
/* 68 */ {0x7F,0x41,0x41,0x22,0x1C}, /* 69 */ {0x7F,0x49,0x49,0x49,0x41},
/* 70 */ {0x7F,0x09,0x09,0x09,0x01}, /* 71 */ {0x3E,0x41,0x49,0x49,0x7A},
/* 72 */ {0x7F,0x08,0x08,0x08,0x7F}, /* 73 */ {0x00,0x41,0x7F,0x41,0x00},
/* 74 */ {0x20,0x40,0x41,0x3F,0x01}, /* 75 */ {0x7F,0x08,0x14,0x22,0x41},
/* 76 */ {0x7F,0x40,0x40,0x40,0x40}, /* 77 */ {0x7F,0x02,0x0C,0x02,0x7F},
/* 78 */ {0x7F,0x04,0x08,0x10,0x7F}, /* 79 */ {0x3E,0x41,0x41,0x41,0x3E},
/* 80 */ {0x7F,0x09,0x09,0x09,0x06}, /* 81 */ {0x3E,0x41,0x51,0x21,0x5E},
/* 82 */ {0x7F,0x09,0x19,0x29,0x46}, /* 83 */ {0x46,0x49,0x49,0x49,0x31},
/* 84 */ {0x01,0x01,0x7F,0x01,0x01}, /* 85 */ {0x3F,0x40,0x40,0x40,0x3F},
/* 86 */ {0x1F,0x20,0x40,0x20,0x1F}, /* 87 */ {0x3F,0x40,0x38,0x40,0x3F},
/* 88 */ {0x63,0x14,0x08,0x14,0x63}, /* 89 */ {0x07,0x08,0x70,0x08,0x07},
/* 90 */ {0x61,0x51,0x49,0x45,0x43},
};

static void draw_char(uint8_t *buf, int BW, int x, int y, char c)
{
    if (c < 32 || c > 90) c = 32;
    const uint8_t *g = FONT5X7[(uint8_t)c - 32];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 7; row++)
            if (bits & (1 << row))
                set_pixel(buf, BW, x + col, y + row, true);
    }
}

static void draw_string(uint8_t *buf, int BW, int x, int y, const char *str)
{
    for (int i = 0; str[i]; i++)
        draw_char(buf, BW, x + i * 6, y, (char)toupper((unsigned char)str[i]));
}

static void draw_string_centered(uint8_t *buf, int BW, int cx, int y, const char *str)
{
    int len = (int)strlen(str);
    int sx  = cx - (len * 6) / 2;
    for (int i = 0; i < len; i++)
        draw_char(buf, BW, sx + i * 6, y, (char)toupper((unsigned char)str[i]));
}

/* ── White-on-black text (inverted) ────────────────────────────────────── */
static void draw_char_w(uint8_t *buf, int BW, int x, int y, char c)
{
    if (c < 32 || c > 90) c = 32;
    const uint8_t *g = FONT5X7[(uint8_t)c - 32];
    for (int col = 0; col < 5; col++) {
        uint8_t bits = g[col];
        for (int row = 0; row < 7; row++)
            if (bits & (1 << row))
                set_pixel(buf, BW, x + col, y + row, false);  // clear = white
    }
}

static void draw_string_w(uint8_t *buf, int BW, int x, int y, const char *str)
{
    for (int i = 0; str[i]; i++)
        draw_char_w(buf, BW, x + i * 6, y, (char)toupper((unsigned char)str[i]));
}

static void draw_string_centered_w(uint8_t *buf, int BW, int cx, int y, const char *str)
{
    int len = (int)strlen(str);
    int sx  = cx - (len * 6) / 2;
    for (int i = 0; i < len; i++)
        draw_char_w(buf, BW, sx + i * 6, y, (char)toupper((unsigned char)str[i]));
}

/* ── Battery icon: 14px wide (12 body + 2 cap) × 8px tall ────────────── */
static void draw_battery(uint8_t *buf, int BW, int x, int y, int pct, bool white)
{
    bool col = !white;
    for (int i = 0; i < 12; i++) { set_pixel(buf,BW,x+i,y,col); set_pixel(buf,BW,x+i,y+7,col); }
    for (int i = 0; i <  8; i++) { set_pixel(buf,BW,x,y+i,col); set_pixel(buf,BW,x+11,y+i,col); }
    for (int i = 2; i <  6; i++) { set_pixel(buf,BW,x+12,y+i,col); set_pixel(buf,BW,x+13,y+i,col); }
    int fw = 1 + pct * 8 / 100;
    if (fw > 8) fw = 8;
    fill_rect(buf, BW, x+2, y+2, fw, 4, col);
}

/* ── Calendar utilities ─────────────────────────────────────────────────── */
static int day_of_week(int y, int m, int d)
{
    static const int t[] = {0,3,2,5,0,3,5,1,4,6,2,4};
    if (m < 3) y--;
    return (y + y/4 - y/100 + y/400 + t[m-1] + d) % 7;
}

static const char* weekday_abbr(int wday)
{
    static const char* days[] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};
    return days[wday & 7];
}

/* ── 90° CW rotation: landscape buf (250×122) → portrait buf (122×250) ─ */
static void rotate_land_to_portrait(const uint8_t *src, uint8_t *dst)
{
    memset(dst, 0xFF, EPD_BUF_SIZE);
    for (int sy = 0; sy < 122; sy++) {
        for (int sx = 0; sx < 250; sx++) {
            int sidx = sy * 250 + sx;
            bool black = !(src[sidx / 8] & (1 << (7 - sidx % 8)));
            if (!black) continue;
            int dx = 121 - sy, dy = sx;
            int didx = dy * 122 + dx;
            dst[didx / 8] &= ~(1 << (7 - didx % 8));
        }
    }
}

/* ═══════════════════════════════════════════════════════════════════════
   PORTRAIT LAYOUT RENDERERS (122×250)
   ═══════════════════════════════════════════════════════════════════════ */

// Layout 2 — Banner: dark header band (22px) + time + info footer
static void render_port_banner(uint8_t *buf, int h, int m,
                                int year, int mo, int d, const ClockStyle &style)
{
    const int BW = EPD_WIDTH, CX = BW / 2;
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, mo, d);
    int wday = day_of_week(year, mo, d);

    fill_rect(buf, BW, 0, 0, BW, 22, true);
    if (style.show_date) {
        draw_string_w(buf, BW, 6, 8, weekday_abbr(wday));
        draw_string_centered_w(buf, BW, CX + 10, 8, date_str);
    }

    // Time: dy=30 → y=30..106
    draw_hhmm(buf, BW, h, m, 30, 20, 76, 5, 1, 12, 8, 6);

    hline(buf, BW, 4, 112, BW - 8, true);
    if (style.show_info && style.info_text[0])
        draw_string_centered(buf, BW, CX, 119, style.info_text);
    if (style.show_info && style.sub_text[0])
        draw_string_centered(buf, BW, CX, 131, style.sub_text);
}

// Layout 3 — Compact: date row + divider + time + divider + info rows
static void render_port_compact(uint8_t *buf, int h, int m,
                                 int year, int mo, int d, const ClockStyle &style)
{
    const int BW = EPD_WIDTH, CX = BW / 2;
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, mo, d);
    int wday = day_of_week(year, mo, d);
    const char *mer = (h < 12) ? "AM" : "PM";

    if (style.show_date) {
        draw_string(buf, BW, 4, 5, weekday_abbr(wday));
        draw_string_centered(buf, BW, CX + 10, 5, date_str);
    }
    hline(buf, BW, 4, 15, BW - 8, true);

    // Time: dy=19 → y=19..95
    draw_hhmm(buf, BW, h, m, 19, 20, 76, 5, 1, 12, 8, 6);
    draw_string(buf, BW, BW - 16, 25, mer);

    hline(buf, BW, 4, 99, BW - 8, true);
    if (style.show_info && style.info_text[0])
        draw_string_centered(buf, BW, CX, 106, style.info_text);
    if (style.show_info && style.sub_text[0])
        draw_string_centered(buf, BW, CX, 118, style.sub_text);
}

/* ═══════════════════════════════════════════════════════════════════════
   LANDSCAPE LAYOUT RENDERERS (draw in 250×122, then rotate to portrait)
   ═══════════════════════════════════════════════════════════════════════ */

// Layout 2 — Info Rail: time in left 168px | sidebar 82px
static void render_land_info_rail(uint8_t *buf, int h, int m,
                                   int year, int mo, int d, const ClockStyle &style)
{
    const int BW = 250, CX_L = 84, CX_R = 209;
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, mo, d);
    int wday = day_of_week(year, mo, d);
    const char *mer = (h < 12) ? "AM" : "PM";

    // Vertical divider at x=168
    for (int y = 0; y < 122; y++) set_pixel(buf, BW, 168, y, true);

    // Left panel: time centered in 168px (startX=(168-89)/2=39)
    draw_hhmm(buf, BW, h, m, 25, 18, 72, 4, 1, 39, 8, 5);

    if (style.show_date) {
        char wd_date[28];
        snprintf(wd_date, sizeof(wd_date), "%s  %s", weekday_abbr(wday), date_str);
        draw_string_centered(buf, BW, CX_L, 108, wd_date);
    }

    // Sidebar: 3 cells divided at y=48 and y=96
    hline(buf, BW, 169, 48, 81, true);
    hline(buf, BW, 169, 96, 81, true);

    // Cell 1 (y=0..47): AM/PM label + info text
    draw_string(buf, BW, 173, 8, "LUNAR");
    draw_string(buf, BW, 212, 8, mer);
    if (style.show_info && style.info_text[0])
        draw_string_centered(buf, BW, CX_R, 23, style.info_text);
    if (style.show_info && style.sub_text[0])
        draw_string_centered(buf, BW, CX_R, 35, style.sub_text);

    // Cell 2 (y=48..95): solar term label
    draw_string_centered(buf, BW, CX_R, 64, "SOLAR TERM");

    // Cell 3 (y=96..121): battery
    draw_battery(buf, BW, 196, 105, 60, false);
}

// Layout 3 — Banded: dark header (22px) + centered time + footer
static void render_land_banded(uint8_t *buf, int h, int m,
                                int year, int mo, int d, const ClockStyle &style)
{
    const int BW = 250, CX = 125;
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, mo, d);
    int wday = day_of_week(year, mo, d);
    const char *mer = (h < 12) ? "AM" : "PM";

    // Dark header
    fill_rect(buf, BW, 0, 0, BW, 22, true);
    if (style.show_date) {
        draw_string_w(buf, BW, 8, 8, date_str);
        draw_string_w(buf, BW, BW - 3*6 - 8, 8, weekday_abbr(wday));
    }
    draw_battery(buf, BW, BW - 22, 7, 60, true);

    // Time: dy=28, centered (startX=80)
    draw_hhmm(buf, BW, h, m, 28, 18, 72, 4, 1, 80, 8, 5);

    // Meridiem + sub text right of time
    draw_string(buf, BW, BW - 22, 38, mer);
    if (style.sub_text[0])
        draw_string(buf, BW, BW - (int)strlen(style.sub_text)*6 - 4, 52, style.sub_text);

    // Footer divider + info
    hline(buf, BW, 4, 104, BW - 8, true);
    if (style.show_info && style.info_text[0])
        draw_string_centered(buf, BW, CX, 112, style.info_text);
}

// Layout 4 — Oversized: date tiny row + left-aligned time + dark footer
static void render_land_oversized(uint8_t *buf, int h, int m,
                                   int year, int mo, int d, const ClockStyle &style)
{
    const int BW = 250;
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, mo, d);
    int wday = day_of_week(year, mo, d);
    const char *mer = (h < 12) ? "AM" : "PM";

    // Date + sub tiny row
    if (style.show_date) {
        draw_string(buf, BW, 6, 5, date_str);
        if (style.sub_text[0])
            draw_string(buf, BW, BW - (int)strlen(style.sub_text)*6 - 6, 5, style.sub_text);
    }
    hline(buf, BW, 4, 15, BW - 8, true);

    // Time: dy=19, left-aligned at startX=4
    draw_hhmm(buf, BW, h, m, 19, 18, 72, 4, 1, 4, 8, 5);

    // AM/PM + weekday on right
    draw_string(buf, BW, BW - 22, 30, mer);
    draw_string(buf, BW, BW - (int)strlen(weekday_abbr(wday))*6 - 4, 44, weekday_abbr(wday));

    // Dark footer (28px): y=94..122
    fill_rect(buf, BW, 0, 94, BW, 28, true);
    if (style.show_info && style.info_text[0])
        draw_string_centered_w(buf, BW, 125, 105, style.info_text);
}

/* ── Main render ─────────────────────────────────────────────────────── */
static uint8_t s_land_buf[EPD_BUF_SIZE];

void clock_face_render(uint8_t *buf,
                       int hour, int min, int sec,
                       int year, int month, int day,
                       const ClockStyle &style)
{
    char date_str[16];
    snprintf(date_str, sizeof(date_str), "%04d-%02d-%02d", year, month, day);

    if (style.rotation == 0) {
        /* ── Portrait 122×250 ── */
        const int BW = EPD_WIDTH, CX = EPD_WIDTH / 2;

        switch (style.layout) {
        case 0:  // Classic
            if (style.show_date)
                draw_string_centered(buf, BW, CX, 6, date_str);
            hline(buf, BW, 4, 18, BW - 8, true);
            draw_hhmm(buf, BW, hour, min, 25, 20, 76, 5, 1, 12, 8, 6);
            hline(buf, BW, 4, 107, BW - 8, true);
            if (style.show_info && style.info_text[0])
                draw_string_centered(buf, BW, CX, 113, style.info_text);
            break;
        case 1:  // Minimal
            draw_hhmm(buf, BW, hour, min, (EPD_HEIGHT - 76) / 2, 20, 76, 5, 1, 12, 8, 6);
            break;
        case 2:  // Banner
            render_port_banner(buf, hour, min, year, month, day, style);
            break;
        case 3:  // Compact
            render_port_compact(buf, hour, min, year, month, day, style);
            break;
        default:
            draw_hhmm(buf, BW, hour, min, (EPD_HEIGHT - 76) / 2, 20, 76, 5, 1, 12, 8, 6);
            break;
        }

    } else {
        /* ── Landscape 250×122 (render then rotate) ── */
        const int BW = 250, CX = 125;
        memset(s_land_buf, 0xFF, EPD_BUF_SIZE);

        switch (style.layout) {
        case 0:  // Classic
            if (style.show_date)
                draw_string_centered(s_land_buf, BW, CX, 6, date_str);
            hline(s_land_buf, BW, 4, 18, BW - 8, true);
            draw_hhmm(s_land_buf, BW, hour, min, 25, 18, 72, 4, 1, 80, 8, 5);
            hline(s_land_buf, BW, 4, 103, BW - 8, true);
            if (style.show_info && style.info_text[0])
                draw_string_centered(s_land_buf, BW, CX, 110, style.info_text);
            break;
        case 1:  // Minimal
            draw_hhmm(s_land_buf, BW, hour, min, (122 - 72) / 2, 18, 72, 4, 1, 80, 8, 5);
            break;
        case 2:  // Info Rail
            render_land_info_rail(s_land_buf, hour, min, year, month, day, style);
            break;
        case 3:  // Banded
            render_land_banded(s_land_buf, hour, min, year, month, day, style);
            break;
        case 4:  // Oversized
            render_land_oversized(s_land_buf, hour, min, year, month, day, style);
            break;
        default:
            draw_hhmm(s_land_buf, BW, hour, min, (122 - 72) / 2, 18, 72, 4, 1, 80, 8, 5);
            break;
        }

        rotate_land_to_portrait(s_land_buf, buf);
    }
}
