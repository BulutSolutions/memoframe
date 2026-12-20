#pragma once

#include "model.h"

#include <stdint.h>

bool settings_store_init();
DisplaySettings settings_store_snapshot(uint32_t* generation = nullptr);
bool settings_store_update(const DisplaySettings& settings);

