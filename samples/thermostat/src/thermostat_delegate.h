/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include <app/clusters/thermostat-server/ThermostatDelegate.h>
#include <app/data-model/Nullable.h>
#include <app/persistence/AttributePersistenceProvider.h>
#include <credentials/FabricTable.h>
#include <lib/core/DataModelTypes.h>

namespace chip {
namespace app {
namespace Clusters {
namespace Thermostat {

class NcsThermostatDelegate : public Delegate
{
public:
	NcsThermostatDelegate(EndpointId endpoint, AttributePersistenceProvider *provider = nullptr,
			      FabricTable *fabricTable = nullptr) :
		mEndpointId(endpoint),
		mProvider(provider), mFabricTable(fabricTable)
	{}

	FabricTable & GetFabricTable() const override;

	CHIP_ERROR Startup(ServerClusterContext & context) override;

	SystemModeEnum GetSystemMode() const override;
	Protocols::InteractionModel::Status SetSystemMode(SystemModeEnum systemMode, bool & changed) override;

	Protocols::InteractionModel::Status GetRunningMode(ThermostatRunningModeEnum & runningMode) const override;
	Protocols::InteractionModel::Status SetRunningMode(ThermostatRunningModeEnum runningMode, bool & changed) override;

	Protocols::InteractionModel::Status GetRunningState(BitMask<RelayStateBitmap> & runningState) const override;
	Protocols::InteractionModel::Status SetRunningState(BitMask<RelayStateBitmap> runningState, bool & changed) override;

	ControlSequenceOfOperationEnum GetControlSequenceOfOperation() const override;
	Protocols::InteractionModel::Status SetControlSequenceOfOperation(ControlSequenceOfOperationEnum seq,
									  bool & changed) override;

	DataModel::Nullable<temperature> GetLocalTemperature() const override;
	Protocols::InteractionModel::Status SetLocalTemperature(DataModel::Nullable<temperature> localTemperature,
								bool & changed) override;

	Protocols::InteractionModel::Status GetOutdoorTemperature(DataModel::Nullable<temperature> & outdoorTemp) const override;
	void SetOutdoorTemperature(DataModel::Nullable<temperature> outdoorTemperature, bool & changed);

	int8_t GetLocalTemperatureCalibration() const override;
	Protocols::InteractionModel::Status SetLocalTemperatureCalibration(int8_t localTemperatureCalibration,
									     bool & changed) override;

	Protocols::InteractionModel::Status GetRemoteSensing(BitMask<RemoteSensingBitmap> & remoteSensing) const override;
	Protocols::InteractionModel::Status SetRemoteSensing(BitMask<RemoteSensingBitmap> remoteSensing, bool & changed) override;

private:
	EndpointId mEndpointId;
	AttributePersistenceProvider *mProvider   = nullptr;
	FabricTable *mFabricTable              = nullptr;

	ControlSequenceOfOperationEnum mControlSequenceOfOperation = ControlSequenceOfOperationEnum::kCoolingAndHeating;

	SystemModeEnum mSystemMode                         = SystemModeEnum::kAuto;
	ThermostatRunningModeEnum mRunningMode             = ThermostatRunningModeEnum::kOff;
	BitMask<RelayStateBitmap> mRunningState            = BitMask<RelayStateBitmap>(0);
	DataModel::Nullable<temperature> mLocalTemperature = DataModel::NullNullable;
	DataModel::Nullable<temperature> mOutdoorTemperature = DataModel::NullNullable;
	int8_t mLocalTemperatureCalibration                = 0;

	BitMask<RemoteSensingBitmap> mRemoteSensing = BitMask<RemoteSensingBitmap>(0);
};

} /* namespace Thermostat */
} /* namespace Clusters */
} /* namespace app */
} /* namespace chip */
