/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include "thermostat_delegate.h"

#include <app/clusters/thermostat-server/CodegenIntegration.h>
#include <app/clusters/thermostat-server/ThermostatCluster.h>
#include <thermostat-hold-delegate-impl.h>
#include <lib/core/DataModelTypes.h>

namespace NcsThermostat
{

constexpr chip::EndpointId kEndpointId = 1;

using Cluster = chip::app::Clusters::Thermostat::ThermostatCluster<
	chip::app::Clusters::Thermostat::NcsThermostatDelegate,
	chip::app::Clusters::Thermostat::ThermostatHeatingSetpoints::Delegate,
	chip::app::Clusters::Thermostat::ThermostatCoolingSetpoints::Delegate,
	chip::app::Clusters::Thermostat::ThermostatAutoSetpoints::Delegate,
	chip::app::Clusters::Thermostat::ThermostatHoldDelegate>;

chip::app::Clusters::Thermostat::NcsThermostatDelegate &Delegate();
Cluster *GetCluster();

} /* namespace NcsThermostat */
