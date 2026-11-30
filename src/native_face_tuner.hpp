#pragma once

#include "mods/api.h"

namespace twilight_visuals::native_face_tuner {
ModResult initialize();
bool available();
void open();
void open_dark_hour_fog();
void shutdown();
}
