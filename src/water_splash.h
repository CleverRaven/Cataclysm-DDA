#pragma once
#ifndef CATA_SRC_WATER_SPLASH_H
#define CATA_SRC_WATER_SPLASH_H

#include "coords_fwd.h"

class Character;
class map;

bool has_splash_water( map &here, const tripoint_bub_ms &p );
bool is_wading( const Character &who );
void draw_water_splash( map &here, const tripoint_bub_ms &p, const tripoint_rel_ms &dp,
                        bool spray );

#endif // CATA_SRC_WATER_SPLASH_H
