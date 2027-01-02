#ifndef ARCADRACER_MENU_H
#define ARCADRACER_MENU_H

#include <stdbool.h>
#include <stddef.h>

#include "npc.h"
#include "vehicle.h"

bool menu_run(char* selected_track, size_t selected_track_size,
              VehicleModelId* selected_vehicle, NpcColor* selected_color);

#endif
