/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "proximity_ranging.h"

#include <app/util/config.h>

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(nrf_proximity_ranging, CONFIG_MATTER_PROXIMITY_RANGING_LOG_LEVEL);

/* The cluster integration is compiled only if the Proximity Ranging cluster is present in the ZAP file. */
#if MATTER_DM_PROXIMITY_RANGING_CLUSTER_SERVER_ENDPOINT_COUNT > 0

#include "ble_rssi_ranging_adapter.h"
#include "clusters/identify.h"

#include <app-common/zap-generated/attributes/Accessors.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <app/clusters/proximity-ranging-server/CodegenIntegration.h>
#include <app/server/Server.h>
#include <app/util/attribute-storage.h>
#include <app/util/endpoint-config-api.h>
#include <platform/DefaultTimerDelegate.h>

using namespace chip;
using namespace chip::app::Clusters;

namespace
{
EndpointId FindEndpointWithServer(ClusterId cluster)
{
	for (uint16_t i = 0; i < emberAfEndpointCount(); i++) {
		EndpointId endpoint = emberAfEndpointFromIndex(i);

		if (emberAfContainsServer(endpoint, cluster)) {
			return endpoint;
		}
	}
	return kInvalidEndpointId;
}
} /* namespace */

CHIP_ERROR Nrf::Matter::InitProximityRanging(ProximityMeasurementCallback callback)
{
	EndpointId endpoint = FindEndpointWithServer(ProximityRanging::Id);

	if (endpoint == kInvalidEndpointId) {
		return CHIP_NO_ERROR;
	}

	uint32_t featureMap = 0;

	if (ProximityRanging::Attributes::FeatureMap::GetDefault(endpoint, featureMap) !=
		    Protocols::InteractionModel::Status::Success ||
	    !BitFlags<ProximityRanging::Feature>(featureMap).Has(ProximityRanging::Feature::kBleBeaconRssi)) {
		LOG_INF("Proximity Ranging on endpoint %u has no BLE Beacon RSSI feature, ranging is not enabled", endpoint);
		return CHIP_NO_ERROR;
	}

	static app::DefaultTimerDelegate sTimerDelegate;
	static BleRssiRangingAdapter sAdapter(Server::GetInstance().GetPersistentStorage());
	static ProximityRanging::RangingAdapter *const sAdapters[] = { &sAdapter };
	static ProximityRanging::ProximityRangingServer sServer(endpoint, sTimerDelegate,
								Span<ProximityRanging::RangingAdapter *const>(sAdapters));

	/* The Identify cluster is mandatory for the Proximity Ranger device type. */
	if (emberAfContainsServer(endpoint, Identify::Id)) {
		static Nrf::Matter::IdentifyCluster sIdentifyCluster(endpoint);
	}

	ReturnErrorOnFailure(sAdapter.Init());
	sAdapter.SetMeasurementObserver(std::move(callback));
	ReturnErrorOnFailure(sServer.Init(BitMask<ProximityRanging::Feature>(ProximityRanging::Feature::kBleBeaconRssi)));

	LOG_INF("Proximity Ranging (BLE Beacon RSSI) enabled on endpoint %u", endpoint);
	return CHIP_NO_ERROR;
}

#else

CHIP_ERROR Nrf::Matter::InitProximityRanging(ProximityMeasurementCallback callback)
{
	return CHIP_NO_ERROR;
}

#endif /* MATTER_DM_PROXIMITY_RANGING_CLUSTER_SERVER_ENDPOINT_COUNT > 0 */
