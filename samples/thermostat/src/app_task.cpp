/*
 * Copyright (c) 2023 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "app_task.h"

#include "temp_sensor_manager.h"
#include "temperature_manager.h"

#include "app/matter_init.h"
#include "app/task_executor.h"
#include "clusters/identify.h"
#include "proximity_ranging/proximity_ranging.h"

#include <app-common/zap-generated/attributes/Accessors.h>
#include <setup_payload/OnboardingCodesUtil.h>

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(app, CONFIG_MATTER_LOG_LEVEL);

using namespace ::chip;
using namespace ::chip::app;
using namespace ::chip::DeviceLayer;

namespace
{
constexpr EndpointId kThermostatEndpointId = 1;

Nrf::Matter::IdentifyCluster sIdentifyCluster(kThermostatEndpointId);

#define TEMPERATURE_BUTTON_MASK DK_BTN2_MSK

#ifdef CONFIG_MATTER_PROXIMITY_RANGING
/* Averaged RSSI above which the user is considered to be at the thermostat, and the hysteresis to leave this state. */
constexpr int kUserNearRssiDbm = -60;
constexpr int kUserNearHysteresisDb = 5;

/* Called with every ranging measurement of the peer (phone) selected by the Proximity Ranging cluster controller. */
void OnProximityMeasurement(const Nrf::Matter::ProximityMeasurement &measurement)
{
	static bool sUserNear;

	LOG_INF("Proximity: RSSI %d dBm (Tx %d dBm), ~%u cm", measurement.rssi, measurement.txPower,
		measurement.distanceCm);

	if (!sUserNear && measurement.rssi >= kUserNearRssiDbm) {
		sUserNear = true;
		LOG_WRN(">>> User is approaching the thermostat (RSSI %d dBm)", measurement.rssi);
	} else if (sUserNear && measurement.rssi < kUserNearRssiDbm - kUserNearHysteresisDb) {
		sUserNear = false;
		LOG_WRN("<<< User moved away from the thermostat (RSSI %d dBm)", measurement.rssi);
	}
}
#endif /* CONFIG_MATTER_PROXIMITY_RANGING */
} /* namespace */

void AppTask::ButtonEventHandler(Nrf::ButtonState state, Nrf::ButtonMask hasChanged)
{
	if (TEMPERATURE_BUTTON_MASK & hasChanged) {
		TemperatureButtonAction action = (TEMPERATURE_BUTTON_MASK & state) ? TemperatureButtonAction::Pushed :
										     TemperatureButtonAction::Released;
		Nrf::PostTask([action] { ThermostatHandler(action); });
	}
}

void AppTask::ThermostatHandler(const TemperatureButtonAction &action)
{
	if (action == TemperatureButtonAction::Pushed) {
		TemperatureManager::Instance().LogThermostatStatus();
	}
}

CHIP_ERROR AppTask::Init()
{
	/* Initialize Matter stack */
	ReturnErrorOnFailure(Nrf::Matter::PrepareServer(Nrf::Matter::InitData{ .mPostServerInitClbk = [] {
		CHIP_ERROR err = TempSensorManager::Instance().Init();
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("TempSensorManager Init fail");
			return err;
		}
		err = TemperatureManager::Instance().Init();
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("TemperatureManager Init fail");
			return err;
		}
#ifdef CONFIG_MATTER_PROXIMITY_RANGING
		err = Nrf::Matter::InitProximityRanging(OnProximityMeasurement);
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("InitProximityRanging fail");
		}
#endif /* CONFIG_MATTER_PROXIMITY_RANGING */
		return err;
	} }));

	if (!Nrf::GetBoard().Init(ButtonEventHandler)) {
		LOG_ERR("User interface initialization failed.");
		return CHIP_ERROR_INCORRECT_STATE;
	}

	/* Register Matter event handler that controls the connectivity status LED based on the captured Matter network
	 * state. */
	ReturnErrorOnFailure(Nrf::Matter::RegisterEventHandler(Nrf::Board::DefaultMatterEventHandler, 0));

	return Nrf::Matter::StartServer();
}

CHIP_ERROR AppTask::StartApp()
{
	ReturnErrorOnFailure(Init());

	while (true) {
		Nrf::DispatchNextTask();
	}

	return CHIP_NO_ERROR;
}
