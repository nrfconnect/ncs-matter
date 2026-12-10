/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "thermostat_cluster.h"

#include <thermostat-hold-delegate-impl.h>
#include <thermostat-setpoints-delegate-impl.h>

using namespace chip;
using namespace chip::app::Clusters::Thermostat;

namespace {
chip::app::Clusters::Thermostat::NcsThermostatDelegate sThermostatDelegate(NcsThermostat::kEndpointId);
ThermostatSetpointsDelegate sSetpointsDelegate(NcsThermostat::kEndpointId);
ThermostatHoldDelegate sHoldDelegate(NcsThermostat::kEndpointId);
} // namespace

namespace NcsThermostat {

chip::app::Clusters::Thermostat::NcsThermostatDelegate & Delegate()
{
	return sThermostatDelegate;
}

Cluster * GetCluster()
{
	return chip::app::Clusters::Thermostat::FindClusterOnEndpoint<Cluster>(kEndpointId);
}

} // namespace NcsThermostat

void MatterThermostatClusterInitCallback(EndpointId endpointId)
{
	ServerInit(endpointId, sThermostatDelegate, static_cast<ThermostatHeatingSetpoints::Delegate &>(sSetpointsDelegate),
		   static_cast<ThermostatCoolingSetpoints::Delegate &>(sSetpointsDelegate),
		   static_cast<ThermostatAutoSetpoints::Delegate &>(sSetpointsDelegate), sHoldDelegate);
}