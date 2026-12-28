#pragma once
#include "ui.h"
extern double radar_lat, radar_lon;
bool radar_draw_map(LvPaint &s, const uint8_t *png, size_t len, uint16_t dim);
