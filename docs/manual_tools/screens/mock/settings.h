#pragma once
#include <stdint.h>
enum { LANG_DE = 0, LANG_EN = 1 };
enum { SAT_NONE = 0, SAT_ISS, SAT_BRIGHT, SAT_VISUAL };
struct mock_cfg { float star_mag; uint8_t sat_set; char sat_extra[8]; uint8_t lang;
                  uint8_t pages_off; float radar_m_per_px; };
extern mock_cfg cfg;
static inline bool page_on(uint8_t) { return true; }
#define L(de, en) (cfg.lang == LANG_EN ? (en) : (de))
