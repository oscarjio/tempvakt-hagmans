#include "relays.h"
#include "config.h"
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include <stdio.h>

static bool cmd_ok;              // önskat läge från larmlogiken
static bool out_state[2];        // faktiskt utgångsläge
static uint32_t mismatch_since[2];
static bool mismatch_active[2];
static bool fault;
static int  fault_relay;

static relay_test_state_t test_state = RTEST_IDLE;
static int      test_step;
static uint32_t test_step_ms;
static char     test_text[96] = "";
static bool     test_ok;          // inga fel hittills i pågående test
static bool     hold_off;         // efter kvittering av reläfel: håll släppt tills återföringen stämmer

static const uint do_pins[2] = { CFG_DO_K1_PIN, CFG_DO_K2_PIN };
static const uint di_pins[2] = { CFG_DI_FB1_PIN, CFG_DI_FB2_PIN };

static void write_out(int i, bool on)
{
    out_state[i] = on;
    gpio_put(do_pins[i], CFG_DO_ACTIVE_HIGH ? on : !on);
}

void relays_init(void)
{
    for (int i = 0; i < 2; i++) {
        gpio_init(do_pins[i]);
        gpio_set_dir(do_pins[i], GPIO_OUT);
        write_out(i, false);                 // släppt = larm tills första godkända mätning
        gpio_init(di_pins[i]);
        gpio_set_dir(di_pins[i], GPIO_IN);
        if (CFG_DI_ACTIVE_LOW) gpio_pull_up(di_pins[i]); else gpio_pull_down(di_pins[i]);
    }
}

void relays_command(bool ok) { cmd_ok = ok; }

bool relays_out(int idx) { return out_state[idx & 1]; }

bool relays_fb(int idx)
{
    bool level = gpio_get(di_pins[idx & 1]);
    return CFG_DI_ACTIVE_LOW ? !level : level;
}

bool relays_fault(void)       { return fault; }
int  relays_fault_relay(void) { return fault ? fault_relay : 0; }
void relays_clear_fault(void)
{
    // Reläerna får inte dras direkt (ett fastnat relä skulle ge en kort "OK"-puls).
    // De hålls släppta tills återföringen visar släppt, sedan släpps spärren.
    hold_off = fault;
    fault = false;
    fault_relay = 0;
    mismatch_active[0] = mismatch_active[1] = false;
}

relay_test_state_t relays_test_state(void) { return test_state; }
const char *relays_test_text(void) { return test_text; }
void relays_test_reset(void) { if (test_state != RTEST_RUNNING) { test_state = RTEST_IDLE; test_text[0] = 0; } }

bool relays_test_start(uint32_t now_ms)
{
    (void)now_ms;
    now_ms = to_ms_since_boot(get_absolute_time());   // färsk tid, inte UI:ns
    if (test_state == RTEST_RUNNING)
        return false;
    if (!cmd_ok || fault) {
        snprintf(test_text, sizeof(test_text), "Kan inte testa: larm är redan aktivt.");
        test_state = RTEST_FAILED;
        return false;
    }
    test_state = RTEST_RUNNING;
    test_ok = true;
    test_step = 0;
    test_step_ms = now_ms;
    snprintf(test_text, sizeof(test_text), "Test pågår: K1 släpps...");
    return true;
}

// Teststeg: 0 = K1 släppt, 1 = båda dragna, 2 = K2 släppt, 3 = båda dragna, klart
static void run_test(uint32_t now_ms, bool fb_enabled)
{
    uint32_t el = now_ms - test_step_ms;
    bool want[2] = { true, true };
    if (test_step == 0) want[0] = false;
    if (test_step == 2) want[1] = false;
    write_out(0, want[0]);
    write_out(1, want[1]);

    uint32_t step_len = (test_step == 0 || test_step == 2) ? 1500 : 800;
    if (el < step_len)
        return;

    // Kontrollera återföringen i slutet av varje steg
    if (fb_enabled) {
        for (int i = 0; i < 2; i++) {
            if (relays_fb(i) != want[i]) {
                test_ok = false;
                snprintf(test_text, sizeof(test_text),
                         "FEL: relä K%d följde inte (steg %d). Kontrollera relä och återföring.",
                         i + 1, test_step + 1);
            }
        }
    }
    test_step++;
    test_step_ms = now_ms;
    if (test_step == 2)
        snprintf(test_text, sizeof(test_text), "Test pågår: K2 släpps...");
    if (test_step >= 4 || !test_ok) {
        if (!fb_enabled) {
            test_state = RTEST_DONE_NO_FB;
            snprintf(test_text, sizeof(test_text),
                     "Klart. Återföring är avslagen - kontrollera att larmet kom fram två gånger.");
        } else if (test_ok) {
            test_state = RTEST_PASSED;
            snprintf(test_text, sizeof(test_text), "Godkänt: båda reläerna släppte och drog som de skulle.");
        } else {
            test_state = RTEST_FAILED;
        }
    }
}

void relays_update(uint32_t now_ms, bool feedback_enabled)
{
    if (test_state == RTEST_RUNNING) {
        if (!cmd_ok) {                       // verkligt larm under testet: avbryt
            test_state = RTEST_FAILED;
            snprintf(test_text, sizeof(test_text), "Testet avbröts av ett verkligt larm.");
        } else {
            run_test(now_ms, feedback_enabled);
            return;
        }
    }

    if (hold_off && (!feedback_enabled || (!relays_fb(0) && !relays_fb(1))))
        hold_off = false;

    // Vid reläfel (eller spärr efter kvittering) släpper båda reläerna
    bool on = cmd_ok && !fault && !hold_off;
    write_out(0, on);
    write_out(1, on);

    if (!feedback_enabled) {
        mismatch_active[0] = mismatch_active[1] = false;
        return;
    }
    for (int i = 0; i < 2; i++) {
        if (relays_fb(i) != out_state[i]) {
            if (!mismatch_active[i]) {
                mismatch_active[i] = true;
                mismatch_since[i] = now_ms;
            } else if (now_ms - mismatch_since[i] > CFG_FEEDBACK_TOLERANCE_MS && !fault) {
                fault = true;
                fault_relay = i + 1;
                printf("Reläfel K%d: utgång=%d återföring=%d\n", i + 1, out_state[i], relays_fb(i));
            }
        } else {
            mismatch_active[i] = false;
        }
    }
}
