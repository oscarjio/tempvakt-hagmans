// Användargränssnitt (LVGL 8.4, 800x480)
//  - Huvudsida: Tank och Omgivning med stora värden, larmgränser och tydlig larmruta
//  - Inställningar (PIN-skyddat): larmgränser, hysteres, fördröjning, dubbla givare,
//    reläåterföring, kalibrering per kanal, Modbus-adress, byt PIN, larmtest
//  - Diagnos: Modbus-status, råvärden, in-/utgångar, händelselogg
#include "ui.h"
#include "lvgl.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "alarm.h"
#include "relays.h"
#include <stdio.h>
#include <string.h>

// ---- Ändra bara när något faktiskt ändras. Skärmen ritas om helt (full_refresh) vid
// varje ändring, så onödiga anrop gör hela gränssnittet segt.
static void set_text(lv_obj_t *l, const char *t)
{
    const char *o = lv_label_get_text(l);
    if (!o || strcmp(o, t) != 0) lv_label_set_text(l, t);
}
static void set_bg(lv_obj_t *o, lv_color_t c)
{
    if (lv_color_to16(lv_obj_get_style_bg_color(o, 0)) != lv_color_to16(c)) lv_obj_set_style_bg_color(o, c, 0);
}
static void set_text_col(lv_obj_t *o, lv_color_t c)
{
    if (lv_color_to16(lv_obj_get_style_text_color(o, 0)) != lv_color_to16(c)) lv_obj_set_style_text_color(o, c, 0);
}
static void set_border_w(lv_obj_t *o, lv_coord_t w)
{
    if (lv_obj_get_style_border_width(o, 0) != w) lv_obj_set_style_border_width(o, w, 0);
}
static void set_hidden(lv_obj_t *o, bool h)
{
    if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) != h) {
        if (h) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN); else lv_obj_clear_flag(o, LV_OBJ_FLAG_HIDDEN);
    }
}

LV_FONT_DECLARE(font_sv_20);
LV_FONT_DECLARE(font_sv_28);
LV_FONT_DECLARE(font_big_96);

#define C_BG      lv_color_hex(0x15181C)
#define C_CARD    lv_color_hex(0x262B31)
#define C_TEXT    lv_color_hex(0xFFFFFF)
#define C_DIM     lv_color_hex(0xA0A8B0)
#define C_GREEN   lv_color_hex(0x2E7D32)
#define C_RED     lv_color_hex(0xC62828)
#define C_RED_DK  lv_color_hex(0x5A1212)
#define C_YELLOW  lv_color_hex(0xF9A825)
#define C_ORANGE  lv_color_hex(0xEF6C00)
#define C_GRAY    lv_color_hex(0x5F6770)
#define C_BLUE    lv_color_hex(0x1E6FD9)

// ---------------------------------------------------------------- hjälpfunktioner
static void fmt_c(char *b, int n, float v)
{
    snprintf(b, n, "%.1f", (double)v);
    for (char *p = b; *p; p++) if (*p == '.') *p = ',';
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, lv_color_t color, const char *txt)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_label_set_text(l, txt);
    return l;
}

static lv_obj_t *mk_button(lv_obj_t *parent, const char *txt, lv_color_t bg, int w, int h,
                           lv_event_cb_t cb, void *user)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_t *l = mk_label(b, &font_sv_20, C_TEXT, txt);
    lv_obj_center(l);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    return b;
}

static lv_obj_t *mk_screen(void)
{
    lv_obj_t *s = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(s, C_BG, 0);
    lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    return s;
}

static lv_obj_t *mk_box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 10, 0);
    lv_obj_set_style_pad_all(o, 10, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static uint32_t ui_now_ms;       // senaste tid från ui_refresh

// ---------------------------------------------------------------- modala rutor
static lv_obj_t *modal;          // aktuell modal (på lv_layer_top)
static lv_obj_t *modal_label;    // text i modalen
static bool modal_is_test;       // modalen visar larmtestet (uppdateras löpande)

static void modal_close(void)
{
    // Asynkront: anropas ofta från en knapp inne i modalen
    if (modal) { lv_obj_del_async(modal); modal = NULL; modal_label = NULL; }
    modal_is_test = false;
}
static void modal_close_cb(lv_event_t *e) { (void)e; modal_close(); relays_test_reset(); }

static lv_obj_t *modal_open(int w, int h)
{
    modal_close();
    modal = lv_obj_create(lv_layer_top());
    lv_obj_set_size(modal, 800, 480);
    lv_obj_set_pos(modal, 0, 0);
    // Täckande bakgrund: halvgenomskinlig blandning av hela skärmen är för tung att rita
    lv_obj_set_style_bg_color(modal, C_BG, 0);
    lv_obj_set_style_bg_opa(modal, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(modal, 0, 0);
    lv_obj_set_style_radius(modal, 0, 0);
    lv_obj_clear_flag(modal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *box = mk_box(modal, (800 - w) / 2, (480 - h) / 2, w, h, C_CARD);
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_border_color(box, C_GRAY, 0);
    return box;
}

static void show_message(const char *title, const char *text)
{
    lv_obj_t *box = modal_open(560, 260);
    lv_obj_t *t = mk_label(box, &font_sv_28, C_TEXT, title);
    lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 0);
    modal_label = mk_label(box, &font_sv_20, C_TEXT, text);
    lv_obj_set_width(modal_label, 520);
    lv_label_set_long_mode(modal_label, LV_LABEL_LONG_WRAP);
    lv_obj_align(modal_label, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_t *b = mk_button(box, "OK", C_BLUE, 160, 56, modal_close_cb, NULL);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, 0);
}

// ---------------------------------------------------------------- skärmar
static lv_obj_t *scr_main, *scr_set, *scr_diag;

// Huvudsida
static lv_obj_t *lbl_status, *pill_status;
static struct {
    lv_obj_t *card, *name, *value, *limit, *ab;
} card[2];
static lv_obj_t *banner, *lbl_msg, *btn_ack;

static void open_settings_pin(void);
static void build_settings(void);
static void build_diag(void);

static void ack_cb(lv_event_t *e) { (void)e; alarm_ack(); }
static void settings_btn_cb(lv_event_t *e) { (void)e; open_settings_pin(); }

static void build_main(void)
{
    scr_main = mk_screen();

    lv_obj_t *t = mk_label(scr_main, &font_sv_28, C_TEXT, "Temperaturövervakning");
    lv_obj_set_pos(t, 16, 14);

    pill_status = mk_box(scr_main, 470, 8, 180, 48, C_GRAY);
    lv_obj_set_style_radius(pill_status, 24, 0);
    lv_obj_set_style_pad_all(pill_status, 0, 0);
    lbl_status = mk_label(pill_status, &font_sv_28, C_TEXT, "STARTAR");
    lv_obj_center(lbl_status);

    lv_obj_t *gear = mk_button(scr_main, LV_SYMBOL_SETTINGS, C_CARD, 120, 48, settings_btn_cb, NULL);
    lv_obj_set_pos(gear, 668, 8);

    for (int i = 0; i < 2; i++) {
        card[i].card = mk_box(scr_main, 10 + i * 395, 66, 385, 250, C_CARD);
        lv_obj_set_style_border_color(card[i].card, C_YELLOW, 0);
        card[i].name = mk_label(card[i].card, &font_sv_28, C_TEXT, i == 0 ? "Tank" : "Omgivning");
        lv_obj_align(card[i].name, LV_ALIGN_TOP_LEFT, 4, 0);
        card[i].value = mk_label(card[i].card, &font_big_96, C_TEXT, "--,-");
        lv_obj_align(card[i].value, LV_ALIGN_CENTER, 0, -8);
        card[i].limit = mk_label(card[i].card, &font_sv_20, C_DIM, "");
        lv_obj_align(card[i].limit, LV_ALIGN_BOTTOM_LEFT, 4, 0);
        card[i].ab = mk_label(card[i].card, &font_sv_20, C_DIM, "");
        lv_obj_align(card[i].ab, LV_ALIGN_BOTTOM_RIGHT, -4, 0);
    }

    banner = mk_box(scr_main, 10, 326, 780, 144, C_GREEN);
    lbl_msg = mk_label(banner, &font_sv_28, C_TEXT, "");
    lv_obj_set_width(lbl_msg, 580);
    lv_label_set_long_mode(lbl_msg, LV_LABEL_LONG_WRAP);
    lv_obj_align(lbl_msg, LV_ALIGN_LEFT_MID, 4, 0);
    btn_ack = mk_button(banner, "Kvittera", lv_color_hex(0x00000), 160, 70, ack_cb, NULL);
    lv_obj_set_style_bg_opa(btn_ack, LV_OPA_40, 0);
    lv_obj_align(btn_ack, LV_ALIGN_RIGHT_MID, 0, 0);
}

// ---------------------------------------------------------------- PIN-knappsats
typedef enum { PIN_OPEN_SETTINGS, PIN_NEW } pin_mode_t;
static pin_mode_t pin_mode;
static char pin_buf[5];
static lv_obj_t *pin_lbl;
static settings_t edit;            // arbetskopia under inställningar

static void pin_show(void)
{
    char s[8] = "";
    int n = strlen(pin_buf);
    for (int i = 0; i < n; i++) s[i] = '*';
    s[n] = 0;
    lv_label_set_text(pin_lbl, n ? s : (pin_mode == PIN_NEW ? "Ny PIN (4 siffror)" : "Ange PIN"));
}

static void pin_matrix_cb(lv_event_t *e)
{
    lv_obj_t *m = lv_event_get_target(e);
    uint16_t id = lv_btnmatrix_get_selected_btn(m);
    const char *txt = lv_btnmatrix_get_btn_text(m, id);
    if (!txt) return;
    int n = strlen(pin_buf);
    if (strcmp(txt, "C") == 0) {
        pin_buf[0] = 0;
    } else if (strcmp(txt, "OK") == 0) {
        if (n != 4) return;
        int val = (pin_buf[0] - '0') * 1000 + (pin_buf[1] - '0') * 100 + (pin_buf[2] - '0') * 10 + (pin_buf[3] - '0');
        if (pin_mode == PIN_OPEN_SETTINGS) {
            if (val == g_settings.pin) {
                modal_close();
                build_settings();
                lv_scr_load(scr_set);
            } else {
                pin_buf[0] = 0;
                lv_label_set_text(pin_lbl, "Fel PIN");
                return;
            }
        } else {
            edit.pin = val;
            modal_close();
            show_message("PIN ändrad", "Den nya PIN-koden gäller när du trycker Spara.");
        }
        return;
    } else if (txt[0] >= '0' && txt[0] <= '9' && n < 4) {
        pin_buf[n] = txt[0];
        pin_buf[n + 1] = 0;
    }
    pin_show();
}

static void pin_open(pin_mode_t mode)
{
    static const char *map[] = { "1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n", "C", "0", "OK", "" };
    pin_mode = mode;
    pin_buf[0] = 0;
    lv_obj_t *box = modal_open(420, 440);
    pin_lbl = mk_label(box, &font_sv_28, C_TEXT, "");
    lv_obj_align(pin_lbl, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_t *m = lv_btnmatrix_create(box);
    lv_btnmatrix_set_map(m, map);
    lv_obj_set_size(m, 380, 300);
    lv_obj_set_style_text_font(m, &font_sv_28, 0);
    lv_obj_align(m, LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_add_event_cb(m, pin_matrix_cb, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_t *c = mk_button(box, "Avbryt", C_GRAY, 160, 44, modal_close_cb, NULL);
    lv_obj_align(c, LV_ALIGN_BOTTOM_MID, 0, 0);
    pin_show();
}

static void open_settings_pin(void) { pin_open(PIN_OPEN_SETTINGS); }

// ---------------------------------------------------------------- inställningar
typedef enum { R_FLOAT, R_U16, R_U8, R_BOOL } row_type_t;
typedef struct {
    const char *label;
    row_type_t type;
    void *ptr;
    float step, min, max;
    const char *unit;
    lv_obj_t *val;
} row_t;

#define NROWS 14
static row_t rows[NROWS];

static void row_show(row_t *r)
{
    char b[32], v[16];
    switch (r->type) {
    case R_FLOAT: fmt_c(v, sizeof v, *(float *)r->ptr); snprintf(b, sizeof b, "%s %s", v, r->unit); break;
    case R_U16:   snprintf(b, sizeof b, "%u %s", *(uint16_t *)r->ptr, r->unit); break;
    case R_U8:    snprintf(b, sizeof b, "%u", *(uint8_t *)r->ptr); break;
    default:      return;
    }
    lv_label_set_text(r->val, b);
}

static void row_step_cb(lv_event_t *e)
{
    intptr_t code = (intptr_t)lv_event_get_user_data(e);
    row_t *r = &rows[code >> 1];
    float dir = (code & 1) ? 1.0f : -1.0f;
    if (r->type == R_FLOAT) {
        float *p = r->ptr;
        float n = *p + dir * r->step;
        n = (float)((int)(n * 10.0f + (n >= 0 ? 0.5f : -0.5f))) / 10.0f;   // avrunda till 0,1
        if (n < r->min) n = r->min;
        if (n > r->max) n = r->max;
        *p = n;
    } else if (r->type == R_U16) {
        uint16_t *p = r->ptr;
        int n = (int)*p + (int)(dir * r->step);
        if (n < (int)r->min) n = (int)r->min;
        if (n > (int)r->max) n = (int)r->max;
        *p = (uint16_t)n;
    } else if (r->type == R_U8) {
        uint8_t *p = r->ptr;
        int n = (int)*p + (int)(dir * r->step);
        if (n < (int)r->min) n = (int)r->min;
        if (n > (int)r->max) n = (int)r->max;
        *p = (uint8_t)n;
    }
    row_show(r);
}

static void row_switch_cb(lv_event_t *e)
{
    row_t *r = lv_event_get_user_data(e);
    *(bool *)r->ptr = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
}

static void add_row(lv_obj_t *list, int idx, const char *label, row_type_t type, void *ptr,
                    float step, float min, float max, const char *unit)
{
    row_t *r = &rows[idx];
    r->label = label; r->type = type; r->ptr = ptr;
    r->step = step; r->min = min; r->max = max; r->unit = unit;

    lv_obj_t *row = lv_obj_create(list);
    lv_obj_set_size(row, 760, 64);
    lv_obj_set_style_bg_color(row, C_CARD, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 6, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l = mk_label(row, &font_sv_20, C_TEXT, label);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 6, 0);

    if (type == R_BOOL) {
        lv_obj_t *sw = lv_switch_create(row);
        lv_obj_set_size(sw, 90, 44);
        lv_obj_align(sw, LV_ALIGN_RIGHT_MID, -10, 0);
        if (*(bool *)ptr) lv_obj_add_state(sw, LV_STATE_CHECKED);
        lv_obj_add_event_cb(sw, row_switch_cb, LV_EVENT_VALUE_CHANGED, r);
        r->val = NULL;
        return;
    }
    lv_obj_t *minus = mk_button(row, LV_SYMBOL_MINUS, C_GRAY, 64, 50, NULL, NULL);
    lv_obj_align(minus, LV_ALIGN_RIGHT_MID, -224, 0);
    lv_obj_t *plus = mk_button(row, LV_SYMBOL_PLUS, C_GRAY, 64, 50, NULL, NULL);
    lv_obj_align(plus, LV_ALIGN_RIGHT_MID, 0, 0);
    intptr_t code = idx << 1;
    lv_obj_add_event_cb(minus, row_step_cb, LV_EVENT_CLICKED, (void *)(code));
    lv_obj_add_event_cb(minus, row_step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(code));
    lv_obj_add_event_cb(plus, row_step_cb, LV_EVENT_CLICKED, (void *)(code | 1));
    lv_obj_add_event_cb(plus, row_step_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *)(code | 1));
    r->val = mk_label(row, &font_sv_28, C_TEXT, "");
    lv_obj_set_width(r->val, 150);
    lv_obj_set_style_text_align(r->val, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(r->val, LV_ALIGN_RIGHT_MID, -70, 0);
    row_show(r);
}

static void goto_main(void)
{
    lv_scr_load(scr_main);
    // Asynkron radering: vi kan anropas från en knapp på sidan som tas bort
    if (scr_set)  { lv_obj_del_async(scr_set);  scr_set = NULL; }
    if (scr_diag) { lv_obj_del_async(scr_diag); scr_diag = NULL; }
}

static void save_cb(lv_event_t *e)
{
    (void)e;
    settings_clamp(&edit);
    g_settings = edit;
    bool ok = settings_save();
    goto_main();
    show_message(ok ? "Sparat" : "Fel",
                 ok ? "Inställningarna är sparade." : "Kunde inte spara i flashminnet. Inställningarna gäller tills strömmen bryts.");
}
static void cancel_cb(lv_event_t *e) { (void)e; goto_main(); }

static void test_cb(lv_event_t *e)
{
    (void)e;
    relays_test_start(ui_now_ms);
    show_message("Larmtest", relays_test_text());
    modal_is_test = true;
}

static void newpin_cb(lv_event_t *e) { (void)e; pin_open(PIN_NEW); }

static void diag_cb(lv_event_t *e)
{
    (void)e;
    build_diag();
    lv_scr_load(scr_diag);
}

static bool edit_loaded;   // true = bygg sidan från 'edit' i stället för g_settings

static void defaults_cb(lv_event_t *e)
{
    (void)e;
    uint16_t pin = edit.pin;
    settings_defaults(&edit);
    edit.pin = pin;                      // PIN-koden behålls
    lv_obj_t *old = scr_set;
    edit_loaded = true;
    build_settings();                    // bygg om sidan med standardvärdena
    lv_scr_load(scr_set);
    lv_obj_del_async(old);
    show_message("Standardvärden", "Standardvärden är inlästa. Tryck Spara för att använda dem.");
}

static void build_settings(void)
{
    if (!edit_loaded) { edit = g_settings; }
    edit_loaded = false;

    scr_set = mk_screen();
    lv_obj_t *t = mk_label(scr_set, &font_sv_28, C_TEXT, "Inställningar");
    lv_obj_set_pos(t, 16, 14);

    lv_obj_t *list = lv_obj_create(scr_set);
    lv_obj_set_pos(list, 0, 60);
    lv_obj_set_size(list, 800, 340);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    int i = 0;
    add_row(list, i++, "Larmgräns tank",            R_FLOAT, &edit.tank_limit,      0.1f, -20, 80, "°C");
    add_row(list, i++, "Larmgräns omgivning",       R_FLOAT, &edit.amb_limit,       0.1f, -20, 80, "°C");
    add_row(list, i++, "Hysteres",                  R_FLOAT, &edit.hysteresis,      0.1f, 0.1f, 5, "°C");
    add_row(list, i++, "Larmfördröjning",           R_U16,   &edit.alarm_delay_s,   1, 0, 600, "s");
    add_row(list, i++, "Dubbla givare tank (kanal 1+3)",      R_BOOL, &edit.tank_dual, 0, 0, 0, "");
    add_row(list, i++, "Dubbla givare omgivning (kanal 2+4)", R_BOOL, &edit.amb_dual,  0, 0, 0, "");
    add_row(list, i++, "Avvikelsegräns A/B",        R_FLOAT, &edit.deviation_limit, 0.1f, 0.2f, 10, "°C");
    add_row(list, i++, "Avvikelsefördröjning",      R_U16,   &edit.deviation_delay_s, 5, 5, 3600, "s");
    add_row(list, i++, "Reläåterföring (DI0/DI1)",  R_BOOL,  &edit.feedback_enabled, 0, 0, 0, "");
    add_row(list, i++, "Justering kanal 1 (tank)",       R_FLOAT, &edit.offset[0], 0.1f, -5, 5, "°C");
    add_row(list, i++, "Justering kanal 2 (omgivning)",  R_FLOAT, &edit.offset[1], 0.1f, -5, 5, "°C");
    add_row(list, i++, "Justering kanal 3 (tank B)",     R_FLOAT, &edit.offset[2], 0.1f, -5, 5, "°C");
    add_row(list, i++, "Justering kanal 4 (omgivning B)",R_FLOAT, &edit.offset[3], 0.1f, -5, 5, "°C");
    add_row(list, i++, "Modbus-adress givarmodul",  R_U8,    &edit.slave_addr,      1, 1, 247, "");

    // Knapprad
    lv_obj_t *bar = lv_obj_create(scr_set);
    lv_obj_set_pos(bar, 0, 404);
    lv_obj_set_size(bar, 800, 76);
    lv_obj_set_style_bg_opa(bar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 6, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    mk_button(bar, "Spara", C_GREEN, 120, 60, save_cb, NULL);
    mk_button(bar, "Avbryt", C_GRAY, 120, 60, cancel_cb, NULL);
    mk_button(bar, "Testa larm", C_ORANGE, 130, 60, test_cb, NULL);
    mk_button(bar, "Diagnos", C_BLUE, 120, 60, diag_cb, NULL);
    mk_button(bar, "Byt PIN", C_GRAY, 120, 60, newpin_cb, NULL);
    mk_button(bar, "Standard", C_GRAY, 120, 60, defaults_cb, NULL);
}

// ---------------------------------------------------------------- diagnos
static lv_obj_t *lbl_diag_left, *lbl_diag_right;

static void diag_back_cb(lv_event_t *e)
{
    (void)e;
    lv_scr_load(scr_set);
    if (scr_diag) { lv_obj_del_async(scr_diag); scr_diag = NULL; }
}

static void build_diag(void)
{
    if (scr_diag) { lv_obj_del_async(scr_diag); scr_diag = NULL; }
    scr_diag = mk_screen();
    lv_obj_t *t = mk_label(scr_diag, &font_sv_28, C_TEXT, "Diagnos");
    lv_obj_set_pos(t, 16, 14);
    lv_obj_t *b = mk_button(scr_diag, "Tillbaka", C_GRAY, 140, 48, diag_back_cb, NULL);
    lv_obj_set_pos(b, 648, 8);
    lbl_diag_left = mk_label(scr_diag, &font_sv_20, C_TEXT, "");
    lv_obj_set_pos(lbl_diag_left, 16, 70);
    lv_obj_set_width(lbl_diag_left, 380);
    lbl_diag_right = mk_label(scr_diag, &font_sv_20, C_TEXT, "");
    lv_obj_set_pos(lbl_diag_right, 410, 70);
    lv_obj_set_width(lbl_diag_right, 380);
    lv_label_set_long_mode(lbl_diag_right, LV_LABEL_LONG_WRAP);
}

static void fmt_uptime(char *b, int n, uint32_t ms)
{
    uint32_t s = ms / 1000;
    snprintf(b, n, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
}

static void refresh_diag(uint32_t now_ms)
{
    char buf[900];
    int n = 0;
    char up[24], v[16];
    fmt_uptime(up, sizeof up, now_ms);
    n += snprintf(buf + n, sizeof buf - n, "Version %s   Drifttid %s\n\n", TEMPVAKT_VERSION, up);
    n += snprintf(buf + n, sizeof buf - n, "Modbus adress %u, %d baud\n", g_settings.slave_addr, CFG_RS485_BAUD);
    n += snprintf(buf + n, sizeof buf - n, "Senast: %s\nOK: %lu   Fel: %lu   I rad: %lu\n\n",
                  mb_result_str(g_sensors.last_result), (unsigned long)g_sensors.ok_count,
                  (unsigned long)g_sensors.err_count, (unsigned long)g_sensors.fails_in_row);
    static const char *chn[4] = { "Tank A", "Omgiv. A", "Tank B", "Omgiv. B" };
    for (int i = 0; i < 4; i++) {
        fmt_c(v, sizeof v, g_sensors.temp[i]);
        n += snprintf(buf + n, sizeof buf - n, "Kanal %d %-9s rå %5d  %s °C %s\n", i + 1, chn[i],
                      (int16_t)g_sensors.raw[i], v, g_sensors.valid[i] ? "" : "(ogiltig)");
    }
    n += snprintf(buf + n, sizeof buf - n, "\nUtgång K1: %s   Återföring 1: %s\nUtgång K2: %s   Återföring 2: %s\n",
                  relays_out(0) ? "dragen" : "släppt", relays_fb(0) ? "till" : "från",
                  relays_out(1) ? "dragen" : "släppt", relays_fb(1) ? "till" : "från");
    set_text(lbl_diag_left, buf);

    n = 0;
    n += snprintf(buf + n, sizeof buf - n, "Händelser (tid sedan start):\n");
    if (g_alarm.log_count == 0)
        n += snprintf(buf + n, sizeof buf - n, "Inga ännu\n");
    for (int i = g_alarm.log_count - 1; i >= 0 && n < (int)sizeof buf - 80; i--) {
        fmt_uptime(up, sizeof up, g_alarm.log[i].t_ms);
        n += snprintf(buf + n, sizeof buf - n, "%s  %s\n", up, g_alarm.log[i].text);
    }
    set_text(lbl_diag_right, buf);
}

// ---------------------------------------------------------------- uppdatering
static void refresh_main(uint32_t now_ms)
{
    (void)now_ms;
    // Ingen blinkning: varje färgbyte ritar om hela skärmen (full_refresh) och gav
    // ett streck/ryck på skärmen varje sekund. Fast röd färg syns lika tydligt.
    char b[48], v[16];

    for (int i = 0; i < 2; i++) {
        point_t *p = &g_alarm.pt[i];
        if (p->value_valid) {
            fmt_c(v, sizeof v, p->value);
            snprintf(b, sizeof b, "%s°", v);
        } else {
            snprintf(b, sizeof b, "--,-");
        }
        set_text(card[i].value, b);
        lv_obj_align(card[i].value, LV_ALIGN_CENTER, 0, -8);

        fmt_c(v, sizeof v, p->limit);
        snprintf(b, sizeof b, "Larmgräns %s °C", v);
        set_text(card[i].limit, b);

        if (p->dual) {
            char va[16], vb[16];
            if (p->a_valid) fmt_c(va, sizeof va, p->a); else strcpy(va, "fel");
            if (p->b_valid) fmt_c(vb, sizeof vb, p->b); else strcpy(vb, "fel");
            snprintf(b, sizeof b, "A %s   B %s", va, vb);
            set_text(card[i].ab, b);
        } else {
            set_text(card[i].ab, "");
        }

        bool alarm = p->high || p->sensor_fault;
        bool warn = p->partial_fault || p->deviation;
        set_bg(card[i].card, alarm ? C_RED : C_CARD);
        set_border_w(card[i].card, warn && !alarm ? 4 : 0);
        set_text_col(card[i].value, p->value_valid ? C_TEXT : C_DIM);
    }

    lv_color_t col;
    const char *st;
    if (g_alarm.starting)          { col = C_GRAY;   st = "STARTAR"; }
    else if (g_alarm.any_alarm)    { col = C_RED; st = "LARM"; }
    else if (g_alarm.any_warning)  { col = C_YELLOW; st = "SERVICE"; }
    else if (g_alarm.unacked)      { col = C_ORANGE; st = "KVITTERA"; }
    else                           { col = C_GREEN;  st = "OK"; }
    set_bg(pill_status, col);
    set_bg(banner, g_alarm.any_alarm && !g_alarm.starting ? C_RED : col);
    set_text(lbl_status, st);

    static char msg[400];
    alarm_describe(msg, sizeof msg);
    set_text(lbl_msg, msg);
    set_hidden(btn_ack, !(g_alarm.unacked || g_alarm.relay_alarm));
}

void ui_refresh(uint32_t now_ms)
{
    ui_now_ms = now_ms;
    lv_obj_t *act = lv_scr_act();
    // Medan en dialog (PIN, meddelande, relätest) är öppen täcker den skärmen:
    // uppdatera inte det som ligger bakom, annars ritas allt om vid varje knapptryck.
    if (!modal) {
        if (act == scr_main) refresh_main(now_ms);
        else if (scr_diag && act == scr_diag) {
            static uint32_t next_diag;
            if ((int32_t)(now_ms - next_diag) >= 0) { next_diag = now_ms + 1000; refresh_diag(now_ms); }
        }
    }

    if (modal_label && modal_is_test && relays_test_state() != RTEST_IDLE)
        set_text(modal_label, relays_test_text());
}

void ui_init(void)
{
    lv_disp_t *d = lv_disp_get_default();
    lv_theme_t *th = lv_theme_default_init(d, C_BLUE, C_ORANGE, true, &font_sv_20);
    lv_disp_set_theme(d, th);
    build_main();
    lv_scr_load(scr_main);
}

#ifdef UI_SIM
// Används bara av PC-simulatorn (sim/) för att ta skärmbilder till README.
void ui_sim_show(int page)
{
    modal_close();
    switch (page) {
    case 0: lv_scr_load(scr_main); break;
    case 1: pin_open(PIN_OPEN_SETTINGS); strcpy(pin_buf, "12"); pin_show(); break;
    case 2: build_settings(); lv_scr_load(scr_set); break;
    case 3: build_diag(); lv_scr_load(scr_diag); break;
    }
}
#endif
