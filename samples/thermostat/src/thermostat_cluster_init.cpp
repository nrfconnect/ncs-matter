/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "temperature_manager.h"
#include "thermostat_cluster.h"

#include <app-common/zap-generated/ids/Clusters.h>
#include <app/data-model-provider/AttributeChangeListener.h>
#include <data-model-providers/codegen/CodegenDataModelProvider.h>
#include <thermostat-hold-delegate-impl.h>
#include <thermostat-setpoints-delegate-impl.h>

using namespace chip;
using namespace chip::app::Clusters::Thermostat;

namespace {
chip::app::Clusters::Thermostat::NcsThermostatDelegate sThermostatDelegate(NcsThermostat::kEndpointId);
ThermostatSetpointsDelegate sSetpointsDelegate(NcsThermostat::kEndpointId);
ThermostatHoldDelegate sHoldDelegate(NcsThermostat::kEndpointId);

class ThermostatAttributeChangeListener final : public chip::app::DataModel::AttributeChangeListener
{
public:
	void OnAttributeChanged(const chip::app::ConcreteAttributePath &path,
				chip::app::DataModel::AttributeChangeType type) override
	{
		(void)type;

		if (path.mClusterId == chip::app::Clusters::Thermostat::Id) {
			TemperatureManager::Instance().OnThermostatAttributeChanged(path);
		}
	}
};

ThermostatAttributeChangeListener sThermostatAttributeChangeListener;
bool sThermostatAttributeChangeListenerRegistered = false;
} /* namespace */

namespace NcsThermostat {

chip::app::Clusters::Thermostat::NcsThermostatDelegate & Delegate()
{
	return sThermostatDelegate;
}

Cluster *GetCluster()
{
	return chip::app::Clusters::Thermostat::FindClusterOnEndpoint<Cluster>(kEndpointId);
}

} /* namespace NcsThermostat */

void MatterThermostatClusterInitCallback(EndpointId endpointId)
{
	ServerInit<NcsThermostat::Cluster>(endpointId, sThermostatDelegate,
			    static_cast<ThermostatHeatingSetpoints::Delegate &>(sSetpointsDelegate),
			    static_cast<ThermostatCoolingSetpoints::Delegate &>(sSetpointsDelegate),
			    static_cast<ThermostatAutoSetpoints::Delegate &>(sSetpointsDelegate), sHoldDelegate);

	if (!sThermostatAttributeChangeListenerRegistered) {
		chip::app::CodegenDataModelProvider::Instance().RegisterAttributeChangeListener(
			sThermostatAttributeChangeListener);
		sThermostatAttributeChangeListenerRegistered = true;
	}
}
