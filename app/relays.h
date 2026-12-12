#pragma once
#include <stdint.h>
#include <stdbool.h>

// Två reläer (K1 på DO0, K2 på DO1) med kontakterna i serie i larmkretsen.
// Fail-safe: reläerna är DRAGNA när allt är normalt och SLÄPPER vid larm.

typedef enum {
    RTEST_IDLE = 0,
    RTEST_RUNNING,
    RTEST_PASSED,
    RTEST_FAILED,
    RTEST_DONE_NO_FB,    // utförd, men återföring är avslagen så inget kunde kontrolleras
} relay_test_state_t;

void relays_init(void);
// Önskat läge från larmlogiken (true = dragna = OK).
void relays_command(bool ok);
// Anropas ofta. Sköter utgångar, återföringskontroll och larmtest.
void relays_update(uint32_t now_ms, bool feedback_enabled);

bool relays_out(int idx);          // aktuellt läge på utgång 0/1 (true = dragen)
bool relays_fb(int idx);           // återföring 0/1 (true = relä draget enligt ingången)
bool relays_fault(void);           // återföringen stämmer inte (låst tills kvittering)
int  relays_fault_relay(void);     // vilket relä (1/2), 0 om inget
void relays_clear_fault(void);

bool relays_test_start(uint32_t now_ms);   // false om test inte kan startas
relay_test_state_t relays_test_state(void);
const char *relays_test_text(void);
void relays_test_reset(void);
