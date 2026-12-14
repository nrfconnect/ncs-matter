/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include "clusters/thermostat_presets.h"

/* Delegate implementing the Presets feature of the Thermostat cluster on the thermostat endpoint. */
Nrf::Matter::ThermostatPresetsDelegate &GetThermostatPresets();
