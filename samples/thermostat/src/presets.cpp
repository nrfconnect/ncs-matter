/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "presets.h"

using namespace chip;
using namespace chip::app::Clusters::Thermostat;
using namespace chip::app::Clusters::Thermostat::Structs;

namespace
{

/* One entry per scenario. The sum of numberOfPresets gives the NumberOfPresets attribute. */
const PresetTypeStruct::Type kPresetTypes[] = {
	{ .presetScenario = PresetScenarioEnum::kOccupied,
	  .numberOfPresets = 1,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kAutomatic) },
	{ .presetScenario = PresetScenarioEnum::kUnoccupied,
	  .numberOfPresets = 1,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kAutomatic) },
	{ .presetScenario = PresetScenarioEnum::kSleep,
	  .numberOfPresets = 1,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kSupportsNames) },
	{ .presetScenario = PresetScenarioEnum::kWake,
	  .numberOfPresets = 1,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kSupportsNames) },
	{ .presetScenario = PresetScenarioEnum::kVacation,
	  .numberOfPresets = 1,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kSupportsNames) },
	{ .presetScenario = PresetScenarioEnum::kUserDefined,
	  .numberOfPresets = 2,
	  .presetTypeFeatures = to_underlying(PresetTypeFeaturesBitmap::kSupportsNames) },
};

/*
 * Setpoints in 0.01°C. They respect the setpoint limits and the MinSetpointDeadBand (2.5°C) of the ZAP
 * configuration, so that activating a preset sets exactly these setpoints.
 */
const Nrf::Matter::ThermostatPresetsDelegate::BuiltInPreset kBuiltInPresets[] = {
	{ .handle = 0x01,
	  .scenario = PresetScenarioEnum::kOccupied,
	  .name = nullptr,
	  .heatingSetpoint = MakeOptional<int16_t>(2000),
	  .coolingSetpoint = MakeOptional<int16_t>(2600) },
	{ .handle = 0x02,
	  .scenario = PresetScenarioEnum::kUnoccupied,
	  .name = nullptr,
	  .heatingSetpoint = MakeOptional<int16_t>(1600),
	  .coolingSetpoint = MakeOptional<int16_t>(3000) },
	{ .handle = 0x03,
	  .scenario = PresetScenarioEnum::kSleep,
	  .name = nullptr,
	  .heatingSetpoint = MakeOptional<int16_t>(1800),
	  .coolingSetpoint = MakeOptional<int16_t>(2800) },
};

} /* namespace */

Nrf::Matter::ThermostatPresetsDelegate &GetThermostatPresets()
{
	static Nrf::Matter::ThermostatPresetsDelegate sPresets({
		.presetTypes = Span<const PresetTypeStruct::Type>(kPresetTypes),
		.builtInPresets = Span<const Nrf::Matter::ThermostatPresetsDelegate::BuiltInPreset>(kBuiltInPresets),
	});
	return sPresets;
}
