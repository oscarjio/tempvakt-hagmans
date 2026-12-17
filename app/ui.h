#pragma once
#include <stdint.h>

void ui_init(void);
// Anropas efter varje ny mätning och regelbundet (uppdaterar värden och larm).
void ui_refresh(uint32_t now_ms);
#ifdef UI_SIM
void ui_sim_show(int page_no);
#endif
