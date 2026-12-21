/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include <lib/core/CHIPError.h>

#include <cstdint>
#include <functional>

namespace Nrf
{
namespace Matter
{
	/** @brief One ranging measurement of the BLE Beacon RSSI technology. */
	struct ProximityMeasurement {
		uint8_t sessionId;
		uint64_t peerBleDeviceId;
		int8_t rssi; /* Averaged RSSI of the verified beacons in dBm. */
		int8_t txPower; /* Tx power declared by the beacon in dBm. */
		uint16_t beacons; /* Number of verified beacons averaged into this measurement. */
		uint16_t distanceCm; /* Rough log-distance estimate in centimeters. */
	};

	/** @brief Called in the Matter thread after each ranging instance that heard the peer. */
	using ProximityMeasurementCallback = std::function<void(const ProximityMeasurement &)>;

#ifdef CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI
	/**
	 * @brief Connect the Proximity Ranging cluster of the application to the BLE RSSI RangingAdapter.
	 *
	 * The cluster is wired only if it is enabled in the ZAP file of the application (the function looks for the
	 * endpoint that hosts it) and its FeatureMap has the BLE Beacon RSSI (BLERBC) feature. Otherwise the function
	 * does nothing and returns success. If the Identify cluster is enabled on the same endpoint, it is initialized too.
	 *
	 * Must be called once, in the Matter thread after the Matter server initialization, for example from
	 * the mPostServerInitClbk of the Nrf::Matter::InitData.
	 *
	 * @param callback Optional application callback called with every measurement of the peer selected by the
	 *                 controller, for example to react to a user approaching the device.
	 * @return CHIP_NO_ERROR on success, other error code otherwise
	 */
	CHIP_ERROR InitProximityRanging(ProximityMeasurementCallback callback = nullptr);
#else
	inline CHIP_ERROR InitProximityRanging(ProximityMeasurementCallback callback = nullptr)
	{
		return CHIP_NO_ERROR;
	}
#endif

} /* namespace Matter */
} /* namespace Nrf */
