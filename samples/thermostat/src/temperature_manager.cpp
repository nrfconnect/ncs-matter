/*
 * Copyright (c) 2023 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "temperature_manager.h"
#include "thermostat_cluster.h"

#include <app-common/zap-generated/cluster-objects.h>
#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <platform/PlatformManager.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(app, CONFIG_CHIP_APP_LOG_LEVEL);

using namespace chip;
using namespace ::chip::DeviceLayer;
using namespace ::chip::app::Clusters;
using namespace chip::app::Clusters::Thermostat::Attributes;
using namespace Protocols::InteractionModel;

namespace
{

/* Convert and return only complete part of value to printable type */
uint8_t ReturnCompleteValue(int16_t Value)
{
	return static_cast<uint8_t>(Value / 100);
}

/* Converts and returns only reminder part of value to printable type.
 * This formula rounds reminder value to one significant figure
 */

uint8_t ReturnRemainderValue(int16_t Value)
{
	return static_cast<uint8_t>((Value % 100 + 5) / 10);
}

} /* namespace */

CHIP_ERROR TemperatureManager::Init()
{
	CHIP_ERROR err = CHIP_NO_ERROR;

	PlatformMgr().LockChipStack();

	auto * cluster = NcsThermostat::GetCluster();
	VerifyOrExit(cluster != nullptr, err = CHIP_ERROR_INCORRECT_STATE);

	mLocalTempCelsius = cluster->GetLocalTemperature();
	VerifyOrExit(Status::Success == NcsThermostat::Delegate().GetOutdoorTemperature(mOutdoorTempCelsius),
		     err = CHIP_IM_GLOBAL_STATUS(Failure));
	mCoolingCelsiusSetPoint = cluster->GetSetpoints().occupiedRange.cooling.Temperature();
	mHeatingCelsiusSetPoint = cluster->GetSetpoints().occupiedRange.heating.Temperature();
	mThermMode              = cluster->GetSystemMode();

exit:
	PlatformMgr().UnlockChipStack();

	return err;
}

void TemperatureManager::LogThermostatStatus()
{
	LOG_INF("Thermostat:");
	LOG_INF("	Mode - %d", static_cast<uint8_t>(mThermMode));
	if (!(GetLocalTemp().IsNull())) {
		int16_t tempValue = GetLocalTemp().Value();
		LOG_INF("	LocalTemperature - %d,%d'C", ReturnCompleteValue(tempValue),
			ReturnRemainderValue(tempValue));
	} else {
		LOG_INF("	LocalTemperature - No Value");
	}
	if (!(GetOutdoorTemp().IsNull())) {
		int16_t tempValue = GetOutdoorTemp().Value();
		LOG_INF("	OutdoorTemperature - %d,%d'C", ReturnCompleteValue(tempValue),
			ReturnRemainderValue(tempValue));
	} else {
		LOG_INF("	OutdoorTemperature - No Value");
	}
	LOG_INF("	HeatingSetpoint - %d,%d'C", ReturnCompleteValue(mHeatingCelsiusSetPoint),
		ReturnRemainderValue(mHeatingCelsiusSetPoint));
	LOG_INF("	CoolingSetpoint - %d,%d'C \n", ReturnCompleteValue(mCoolingCelsiusSetPoint),
		ReturnRemainderValue(mCoolingCelsiusSetPoint));
}

void TemperatureManager::OnThermostatAttributeChanged(const chip::app::ConcreteAttributePath &path)
{
	auto * cluster = NcsThermostat::GetCluster();
	VerifyOrReturn(cluster != nullptr, LOG_ERR("Thermostat cluster not initialized"));

	switch (path.mAttributeId) {
	case LocalTemperature::Id: {
		mLocalTempCelsius = cluster->GetLocalTemperature();
	} break;

	case OutdoorTemperature::Id: {
		VerifyOrReturn(Status::Success == NcsThermostat::Delegate().GetOutdoorTemperature(mOutdoorTempCelsius),
			       LOG_ERR("Failed to get Thermostat OutdoorTemperature attribute"));
	} break;

	case OccupiedCoolingSetpoint::Id: {
		mCoolingCelsiusSetPoint = cluster->GetSetpoints().occupiedRange.cooling.Temperature();
	} break;

	case OccupiedHeatingSetpoint::Id: {
		mHeatingCelsiusSetPoint = cluster->GetSetpoints().occupiedRange.heating.Temperature();
	} break;

	case SystemMode::Id: {
		mThermMode = cluster->GetSystemMode();
	} break;

	default:
		return;
	}

	LogThermostatStatus();
}

void TemperatureManager::AttributeChangeHandler(EndpointId endpointId, AttributeId attributeId, uint8_t *value,
						uint16_t size)
{
	(void)value;
	(void)size;

	OnThermostatAttributeChanged({ endpointId, Thermostat::Id, attributeId });
}

app::DataModel::Nullable<int16_t> TemperatureManager::GetLocalTemp()
{
	return mLocalTempCelsius;
}

app::DataModel::Nullable<int16_t> TemperatureManager::GetOutdoorTemp()
{
	return mOutdoorTempCelsius;
}
