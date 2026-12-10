/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "thermostat_delegate.h"

#include <app-common/zap-generated/ids/Attributes.h>
#include <app-common/zap-generated/ids/Clusters.h>
#include <app/persistence/AttributePersistence.h>
#include <app/persistence/AttributePersistenceProviderInstance.h>
#include <app/server-cluster/ServerClusterContext.h>
#include <app/server/Server.h>
#include <lib/support/logging/CHIPLogging.h>

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters::Thermostat;
using namespace chip::app::Clusters::Thermostat::Attributes;
using namespace chip::Protocols::InteractionModel;

FabricTable &NcsThermostatDelegate::GetFabricTable() const
{
	return mFabricTable != nullptr ? *mFabricTable : Server::GetInstance().GetFabricTable();
}

CHIP_ERROR NcsThermostatDelegate::Startup(ServerClusterContext &context)
{
	AttributePersistenceProvider *provider = mProvider != nullptr ? mProvider : GetAttributePersistenceProvider();
	VerifyOrReturnError(provider != nullptr, CHIP_ERROR_PERSISTED_STORAGE_FAILED);

	AttributePersistence persistence(*provider);

	persistence.LoadNativeEndianValue({ mEndpointId, Thermostat::Id, SystemMode::Id }, mSystemMode,
					  SystemModeEnum::kAuto);
	persistence.LoadNativeEndianValue({ mEndpointId, Thermostat::Id, ControlSequenceOfOperation::Id },
					  mControlSequenceOfOperation, mControlSequenceOfOperation);

	uint8_t remoteSensing = 0;

	if (persistence.LoadNativeEndianValue({ mEndpointId, Thermostat::Id, RemoteSensing::Id }, remoteSensing,
					      remoteSensing)) {
		mRemoteSensing = BitMask<RemoteSensingBitmap>(remoteSensing);
	}

	persistence.LoadNativeEndianValue({ mEndpointId, Thermostat::Id, LocalTemperatureCalibration::Id },
					  mLocalTemperatureCalibration, mLocalTemperatureCalibration);

	return CHIP_NO_ERROR;
}

SystemModeEnum NcsThermostatDelegate::GetSystemMode() const
{
	return mSystemMode;
}

Status NcsThermostatDelegate::SetSystemMode(SystemModeEnum systemMode, bool &changed)
{
	changed = false;

	if (mSystemMode == systemMode) {
		return Status::Success;
	}

	AttributePersistenceProvider *provider = mProvider != nullptr ? mProvider : GetAttributePersistenceProvider();
	VerifyOrReturnError(provider != nullptr, Status::InvalidInState);

	AttributePersistence persistence(*provider);

	CHIP_ERROR result =
		persistence.StoreNativeEndianValue({ mEndpointId, Thermostat::Id, SystemMode::Id }, systemMode);

	if (result != CHIP_NO_ERROR) {
		ChipLogError(Zcl, "Failed to store SystemMode attribute");
		return Status::Failure;
	}

	mSystemMode = systemMode;
	changed = true;

	return Status::Success;
}

Status NcsThermostatDelegate::GetRunningMode(ThermostatRunningModeEnum &runningMode) const
{
	runningMode = mRunningMode;

	return Status::Success;
}

Status NcsThermostatDelegate::SetRunningMode(ThermostatRunningModeEnum runningMode, bool &changed)
{
	changed = false;

	if (mRunningMode == runningMode) {
		return Status::Success;
	}

	mRunningMode = runningMode;
	changed = true;

	return Status::Success;
}

Status NcsThermostatDelegate::GetRunningState(BitMask<RelayStateBitmap> &runningState) const
{
	runningState = mRunningState;

	return Status::Success;
}

Status NcsThermostatDelegate::SetRunningState(BitMask<RelayStateBitmap> runningState, bool &changed)
{
	changed = false;

	if (mRunningState == runningState) {
		return Status::Success;
	}

	mRunningState = runningState;
	changed = true;

	return Status::Success;
}

ControlSequenceOfOperationEnum NcsThermostatDelegate::GetControlSequenceOfOperation() const
{
	return mControlSequenceOfOperation;
}

Status NcsThermostatDelegate::SetControlSequenceOfOperation(ControlSequenceOfOperationEnum seq, bool &changed)
{
	changed = false;

	if (mControlSequenceOfOperation == seq) {
		return Status::Success;
	}

	AttributePersistenceProvider *provider = mProvider != nullptr ? mProvider : GetAttributePersistenceProvider();
	VerifyOrReturnError(provider != nullptr, Status::InvalidInState);

	AttributePersistence persistence(*provider);

	CHIP_ERROR result = persistence.StoreNativeEndianValue(
		{ mEndpointId, Thermostat::Id, ControlSequenceOfOperation::Id }, seq);

	if (result != CHIP_NO_ERROR) {
		ChipLogError(Zcl, "Failed to store ControlSequenceOfOperation attribute");
		return Status::Failure;
	}

	mControlSequenceOfOperation = seq;
	changed = true;

	return Status::Success;
}

DataModel::Nullable<temperature> NcsThermostatDelegate::GetLocalTemperature() const
{
	return mLocalTemperature;
}

Status NcsThermostatDelegate::SetLocalTemperature(DataModel::Nullable<temperature> temp, bool &changed)
{
	changed = false;

	if (mLocalTemperature == temp) {
		return Status::Success;
	}

	mLocalTemperature = temp;
	changed = true;

	return Status::Success;
}

Status NcsThermostatDelegate::GetOutdoorTemperature(DataModel::Nullable<temperature> &outdoorTemp) const
{
	outdoorTemp = mOutdoorTemperature;

	return Status::Success;
}

void NcsThermostatDelegate::SetOutdoorTemperature(DataModel::Nullable<temperature> outdoorTemperature, bool &changed)
{
	changed = (mOutdoorTemperature != outdoorTemperature);

	if (changed) {
		mOutdoorTemperature = outdoorTemperature;
	}
}

int8_t NcsThermostatDelegate::GetLocalTemperatureCalibration() const
{
	return mLocalTemperatureCalibration;
}

Status NcsThermostatDelegate::SetLocalTemperatureCalibration(int8_t temp, bool &changed)
{
	changed = false;

	if (mLocalTemperatureCalibration == temp) {
		return Status::Success;
	}

	AttributePersistenceProvider *provider = mProvider != nullptr ? mProvider : GetAttributePersistenceProvider();
	VerifyOrReturnError(provider != nullptr, Status::InvalidInState);

	AttributePersistence persistence(*provider);

	CHIP_ERROR result = persistence.StoreNativeEndianValue(
		{ mEndpointId, Thermostat::Id, LocalTemperatureCalibration::Id }, temp);

	if (result != CHIP_NO_ERROR) {
		ChipLogError(Zcl, "Failed to store LocalTemperatureCalibration attribute");
		return Status::Failure;
	}

	mLocalTemperatureCalibration = temp;
	changed = true;

	return Status::Success;
}

Status NcsThermostatDelegate::GetRemoteSensing(BitMask<RemoteSensingBitmap> &remoteSensing) const
{
	remoteSensing = mRemoteSensing;
	return Status::Success;
}

Status NcsThermostatDelegate::SetRemoteSensing(BitMask<RemoteSensingBitmap> sensing, bool &changed)
{
	changed = false;

	if (mRemoteSensing == sensing) {
		return Status::Success;
	}

	AttributePersistenceProvider *provider = mProvider != nullptr ? mProvider : GetAttributePersistenceProvider();
	VerifyOrReturnError(provider != nullptr, Status::InvalidInState);

	AttributePersistence persistence(*provider);

	CHIP_ERROR result =
		persistence.StoreNativeEndianValue({ mEndpointId, Thermostat::Id, RemoteSensing::Id }, sensing.Raw());

	if (result != CHIP_NO_ERROR) {
		ChipLogError(Zcl, "Failed to store RemoteSensing attribute");
		return Status::Failure;
	}

	mRemoteSensing = sensing;
	changed = true;

	return Status::Success;
}
