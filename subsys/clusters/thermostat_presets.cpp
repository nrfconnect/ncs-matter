/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "thermostat_presets.h"

#include <app-common/zap-generated/attributes/Accessors.h>
#include <app/MessageDef/StatusIB.h>
#include <app/clusters/thermostat-server/ThermostatCluster.h>
#include <app/clusters/thermostat-server/ThermostatClusterEvents.h>
#include <app/reporting/reporting.h>
#include <lib/core/TLV.h>
#include <lib/support/CodeUtils.h>
#include <platform/KeyValueStoreManager.h>
#include <platform/PlatformManager.h>

#include <zephyr/logging/log.h>

#include <algorithm>
#include <cstdio>

LOG_MODULE_REGISTER(nrf_matter_thermostat_presets, CONFIG_CHIP_APP_LOG_LEVEL);

using namespace chip;
using namespace chip::app;
using namespace chip::app::Clusters;
using namespace chip::app::Clusters::Thermostat;
using namespace chip::app::Clusters::Thermostat::Structs;
using chip::DeviceLayer::PersistedStorage::KeyValueStoreMgr;
using chip::Protocols::InteractionModel::Status;

/* Defined by the Thermostat cluster server: clamp a setpoint to the setpoint limits of the endpoint. */
namespace chip::app::Clusters::Thermostat
{
int16_t EnforceHeatingSetpointLimits(int16_t heatingSetpoint, EndpointId endpoint);
int16_t EnforceCoolingSetpointLimits(int16_t coolingSetpoint, EndpointId endpoint);
} /* namespace chip::app::Clusters::Thermostat */

namespace
{

/* Maximum TLV size of one preset: 16 byte handle, 64 character name, scenario, setpoints and built-in flag. */
constexpr size_t kMaxPresetTlvSize = 112;
constexpr size_t kPresetsStorageSize = Nrf::Matter::ThermostatPresetsDelegate::kMaxPresets * kMaxPresetTlvSize + 8;

/* Storage key: "thermostat/<endpoint>/<name>". */
constexpr size_t kStorageKeySize = 40;
constexpr char kPresetsKeyName[] = "presets";
constexpr char kActivePresetHandleKeyName[] = "active-preset";

const char *ScenarioToString(PresetScenarioEnum scenario)
{
	switch (scenario) {
	case PresetScenarioEnum::kOccupied:
		return "Occupied";
	case PresetScenarioEnum::kUnoccupied:
		return "Unoccupied";
	case PresetScenarioEnum::kSleep:
		return "Sleep";
	case PresetScenarioEnum::kWake:
		return "Wake";
	case PresetScenarioEnum::kVacation:
		return "Vacation";
	case PresetScenarioEnum::kGoingToSleep:
		return "GoingToSleep";
	case PresetScenarioEnum::kUserDefined:
		return "UserDefined";
	default:
		return "Unknown";
	}
}

bool HandleMatches(const PresetStructWithOwnedMembers &preset, const ByteSpan &handle)
{
	return !preset.GetPresetHandle().IsNull() && preset.GetPresetHandle().Value().data_equal(handle);
}

DataModel::Nullable<ByteSpan> ToNullable(const ByteSpan &handle)
{
	return handle.empty() ? DataModel::Nullable<ByteSpan>() : DataModel::MakeNullable(handle);
}

void FillBuiltInPreset(PresetStructWithOwnedMembers &preset,
		       const Nrf::Matter::ThermostatPresetsDelegate::BuiltInPreset &builtIn)
{
	const uint8_t handle[] = { builtIn.handle };

	preset.SetPresetScenario(builtIn.scenario);
	/* Cannot fail: the handle and the name fit in the preset buffers. */
	TEMPORARY_RETURN_IGNORED preset.SetPresetHandle(DataModel::MakeNullable(ByteSpan(handle)));
	if (builtIn.name != nullptr) {
		TEMPORARY_RETURN_IGNORED preset.SetName(
			MakeOptional(DataModel::MakeNullable(CharSpan::fromCharString(builtIn.name))));
	} else {
		TEMPORARY_RETURN_IGNORED preset.SetName(NullOptional);
	}
	preset.SetHeatingSetpoint(builtIn.heatingSetpoint);
	preset.SetCoolingSetpoint(builtIn.coolingSetpoint);
	preset.SetBuiltIn(DataModel::MakeNullable(true));
}

} /* namespace */

namespace Nrf
{
namespace Matter
{

	CHIP_ERROR ThermostatPresetsDelegate::Handle::Set(const DataModel::Nullable<ByteSpan> &handle)
	{
		if (handle.IsNull()) {
			size = 0;
			return CHIP_NO_ERROR;
		}
		VerifyOrReturnError(!handle.Value().empty() && handle.Value().size() <= sizeof(data),
				    CHIP_ERROR_INVALID_ARGUMENT);
		memcpy(data, handle.Value().data(), handle.Value().size());
		size = handle.Value().size();
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::Init(EndpointId endpoint)
	{
		VerifyOrReturnError(IsConfigValid(), CHIP_ERROR_INVALID_ARGUMENT,
				    LOG_ERR("Invalid thermostat presets configuration"));

		/* The endpoint is needed to build the storage keys. SetDefaultDelegate() sets it again. */
		SetEndpointId(endpoint);
		InitializeBuiltInPresets();

		CHIP_ERROR err = LoadPresets();
		if (err == CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND) {
			LOG_INF("Endpoint %u: no stored presets, using the built-in presets", endpoint);
		} else if (err != CHIP_NO_ERROR) {
			LOG_ERR("Endpoint %u: failed to load the presets (%" CHIP_ERROR_FORMAT
				"), using the built-in presets",
				endpoint, err.Format());
			InitializeBuiltInPresets();
		}

		err = LoadActivePresetHandle();
		if (err != CHIP_NO_ERROR && err != CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND) {
			LOG_ERR("Endpoint %u: failed to load the active preset (%" CHIP_ERROR_FORMAT ")", endpoint,
				err.Format());
		}

		/* Drop a stored handle that matches no preset, for example if the presets could not be loaded. */
		if (!mActivePresetHandle.IsNull() && FindPreset(mActivePresetHandle.Span()) == nullptr) {
			mActivePresetHandle.size = 0;
			LogErrorOnFailure(SaveActivePresetHandle());
		}
		mReportedActivePresetHandle = mActivePresetHandle;

		Thermostat::SetDefaultDelegate(endpoint, this);
		return CHIP_NO_ERROR;
	}

	bool ThermostatPresetsDelegate::IsConfigValid() const
	{
		VerifyOrReturnValue(!mConfig.presetTypes.empty(), false, LOG_ERR("No preset types"));
		VerifyOrReturnValue(mConfig.builtInPresets.size() <= kMaxPresets, false,
				    LOG_ERR("Too many built-in presets, increase CONFIG_MATTER_THERMOSTAT_PRESETS_MAX"));

		for (size_t i = 0; i < mConfig.presetTypes.size(); i++) {
			for (size_t j = 0; j < i; j++) {
				VerifyOrReturnValue(mConfig.presetTypes[i].presetScenario !=
							    mConfig.presetTypes[j].presetScenario,
						    false, LOG_ERR("Several preset types for the same scenario"));
			}
		}

		for (size_t i = 0; i < mConfig.builtInPresets.size(); i++) {
			const BuiltInPreset &builtIn = mConfig.builtInPresets[i];
			const PresetTypeStruct::Type *presetType = nullptr;

			for (const PresetTypeStruct::Type &type : mConfig.presetTypes) {
				if (type.presetScenario == builtIn.scenario) {
					presetType = &type;
				}
			}
			VerifyOrReturnValue(presetType != nullptr, false,
					    LOG_ERR("No preset type for built-in preset 0x%02x", builtIn.handle));
			VerifyOrReturnValue(builtIn.name == nullptr ||
						    presetType->presetTypeFeatures.Has(
							    PresetTypeFeaturesBitmap::kSupportsNames),
					    false, LOG_ERR("Built-in preset 0x%02x has a name", builtIn.handle));
			VerifyOrReturnValue(builtIn.handle != 0, false, LOG_ERR("Built-in preset handle 0x00"));

			for (size_t j = 0; j < i; j++) {
				VerifyOrReturnValue(builtIn.handle != mConfig.builtInPresets[j].handle, false,
						    LOG_ERR("Duplicate built-in preset handle 0x%02x", builtIn.handle));
			}
		}
		return true;
	}

	void ThermostatPresetsDelegate::InitializeBuiltInPresets()
	{
		mPresetCount = 0;
		for (const BuiltInPreset &builtIn : mConfig.builtInPresets) {
			FillBuiltInPreset(mPresets[mPresetCount++], builtIn);
		}
	}

	void ThermostatPresetsDelegate::RestoreActivePreset()
	{
		VerifyOrReturn(!mActivePresetHandle.IsNull());

		Handle handle = mActivePresetHandle;
		CHIP_ERROR err = SetActivePresetHandle(DataModel::MakeNullable(handle.Span()));
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("Endpoint %u: failed to restore the active preset (%" CHIP_ERROR_FORMAT ")",
				mEndpointId, err.Format());
			TEMPORARY_RETURN_IGNORED SetActivePresetHandle(DataModel::NullNullable);
			return;
		}

		/*
		 * Applying the setpoints briefly clears the active preset, and the application may log its state at
		 * that time. The handle is then unchanged and is not logged again: log the restored preset here.
		 */
		LogActivePreset();
	}

	void ThermostatPresetsDelegate::LogActivePreset()
	{
		if (mActivePresetHandle.IsNull()) {
			LOG_INF("	ActivePreset - None");
			return;
		}

		const PresetStructWithOwnedMembers *preset = FindPreset(mActivePresetHandle.Span());
		VerifyOrReturn(preset != nullptr, LOG_INF("	ActivePreset - Unknown"));

		LOG_INF("	ActivePreset - %s (handle 0x%02x)", ScenarioToString(preset->GetPresetScenario()),
			mActivePresetHandle.data[0]);
	}

	std::optional<System::Clock::Milliseconds16>
	ThermostatPresetsDelegate::GetMaxAtomicWriteTimeout(AttributeId attributeId)
	{
		if (attributeId == Attributes::Presets::Id) {
			return System::Clock::Milliseconds16(mConfig.atomicWriteTimeoutMs);
		}
		return std::nullopt;
	}

	CHIP_ERROR ThermostatPresetsDelegate::GetPresetTypeAtIndex(size_t index, PresetTypeStruct::Type &presetType)
	{
		VerifyOrReturnError(index < mConfig.presetTypes.size(), CHIP_ERROR_PROVIDER_LIST_EXHAUSTED);
		presetType = mConfig.presetTypes[index];
		return CHIP_NO_ERROR;
	}

	uint8_t ThermostatPresetsDelegate::GetNumberOfPresets()
	{
		/* NumberOfPresets is the capacity of the Presets attribute, not the number of presets in it. */
		size_t capacity = 0;
		for (const PresetTypeStruct::Type &presetType : mConfig.presetTypes) {
			capacity += presetType.numberOfPresets;
		}
		return static_cast<uint8_t>(std::min<size_t>(capacity, kMaxPresets));
	}

	CHIP_ERROR ThermostatPresetsDelegate::GetPresetAtIndex(size_t index, PresetStructWithOwnedMembers &preset)
	{
		VerifyOrReturnError(index < mPresetCount, CHIP_ERROR_PROVIDER_LIST_EXHAUSTED);
		preset = mPresets[index];
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::GetActivePresetHandle(DataModel::Nullable<MutableByteSpan> &activePresetHandle)
	{
		if (mActivePresetHandle.IsNull()) {
			activePresetHandle.SetNull();
			return CHIP_NO_ERROR;
		}
		return CopySpanToMutableSpan(mActivePresetHandle.Span(), activePresetHandle.Value());
	}

	CHIP_ERROR ThermostatPresetsDelegate::SetActivePresetHandle(const DataModel::Nullable<ByteSpan> &newActivePresetHandle)
	{
		/*
		 * The change is reported, stored and generates the ActivePresetChange event later, once for all the
		 * changes made while the current command is processed. When a preset is activated, a setpoint change
		 * makes the server clear the active preset before it is set to the new preset, either while this
		 * delegate applies the setpoints, or before the server calls this function if it applies them itself:
		 * subscribers then get a single A -> B change instead of A -> null -> B.
		 */
		if (newActivePresetHandle.IsNull()) {
			mActivePresetHandle.size = 0;
			ScheduleActivePresetNotification();
			return CHIP_NO_ERROR;
		}

		/* Copy the handle, as the span may become invalid while the setpoints are applied. */
		Handle target;
		ReturnErrorOnFailure(target.Set(newActivePresetHandle));

		/* The server has already checked that the handle exists in the Presets attribute. */
		const PresetStructWithOwnedMembers *preset = FindPreset(target.Span());
		VerifyOrReturnError(preset != nullptr, CHIP_ERROR_NOT_FOUND);

		/*
		 * Apply the setpoints first: a setpoint change makes the server clear the active preset. On error, a
		 * setpoint may have been changed, and the active preset is then cleared.
		 */
		ReturnErrorOnFailure(ApplyPresetSetpoints(*preset));

		mActivePresetHandle = target;
		ScheduleActivePresetNotification();
		return CHIP_NO_ERROR;
	}

	void ThermostatPresetsDelegate::InitializePendingPresets()
	{
		for (mPendingPresetCount = 0; mPendingPresetCount < mPresetCount; mPendingPresetCount++) {
			mPendingPresets[mPendingPresetCount] = mPresets[mPendingPresetCount];
		}
	}

	CHIP_ERROR ThermostatPresetsDelegate::AppendToPendingPresetList(const PresetStructWithOwnedMembers &preset)
	{
		VerifyOrReturnError(mPendingPresetCount < kMaxPresets, CHIP_ERROR_NO_MEMORY);

		PresetStructWithOwnedMembers &pendingPreset = mPendingPresets[mPendingPresetCount];
		pendingPreset = preset;

		/* A new preset has a null handle: allocate a handle that no existing or pending preset uses. */
		if (preset.GetPresetHandle().IsNull()) {
			uint8_t handle = 1;
			while (IsHandleInUse(handle)) {
				VerifyOrReturnError(handle < UINT8_MAX, CHIP_ERROR_NO_MEMORY);
				handle++;
			}
			const uint8_t handleData[] = { handle };
			ReturnErrorOnFailure(pendingPreset.SetPresetHandle(DataModel::MakeNullable(ByteSpan(handleData))));
		}

		/* The server intends to clamp the setpoints of the pending presets, but only clamps a copy. */
		EnforceSetpointLimits(pendingPreset);

		mPendingPresetCount++;
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::GetPendingPresetAtIndex(size_t index, PresetStructWithOwnedMembers &preset)
	{
		VerifyOrReturnError(index < mPendingPresetCount, CHIP_ERROR_PROVIDER_LIST_EXHAUSTED);
		preset = mPendingPresets[index];
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::CommitPendingPresets()
	{
		for (mPresetCount = 0; mPresetCount < mPendingPresetCount; mPresetCount++) {
			mPresets[mPresetCount] = mPendingPresets[mPresetCount];
		}
		MatterReportingAttributeChangeCallback(mEndpointId, Thermostat::Id, Attributes::Presets::Id);

		/* The presets are committed in RAM even if they cannot be stored: they are then lost on reboot. */
		CHIP_ERROR err = SavePresets();
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("Endpoint %u: failed to store the presets (%" CHIP_ERROR_FORMAT ")", mEndpointId,
				err.Format());
		}

		/*
		 * The server rejects the commit if the active preset was removed. The active preset may have been
		 * modified, so its setpoints are applied again.
		 */
		if (!mActivePresetHandle.IsNull()) {
			Handle handle = mActivePresetHandle;
			return SetActivePresetHandle(DataModel::MakeNullable(handle.Span()));
		}
		return CHIP_NO_ERROR;
	}

	void ThermostatPresetsDelegate::ClearPendingPresetList() { mPendingPresetCount = 0; }

	const PresetStructWithOwnedMembers *ThermostatPresetsDelegate::FindPreset(const ByteSpan &handle) const
	{
		for (uint8_t i = 0; i < mPresetCount; i++) {
			if (HandleMatches(mPresets[i], handle)) {
				return &mPresets[i];
			}
		}
		return nullptr;
	}

	bool ThermostatPresetsDelegate::IsHandleInUse(uint8_t handle) const
	{
		const ByteSpan handleSpan(&handle, 1);

		for (uint8_t i = 0; i < mPresetCount; i++) {
			if (HandleMatches(mPresets[i], handleSpan)) {
				return true;
			}
		}
		for (uint8_t i = 0; i < mPendingPresetCount; i++) {
			if (HandleMatches(mPendingPresets[i], handleSpan)) {
				return true;
			}
		}
		return false;
	}

	void ThermostatPresetsDelegate::EnforceSetpointLimits(PresetStructWithOwnedMembers &preset) const
	{
		if (preset.GetHeatingSetpoint().HasValue()) {
			preset.SetHeatingSetpoint(
				MakeOptional(EnforceHeatingSetpointLimits(preset.GetHeatingSetpoint().Value(), mEndpointId)));
		}
		if (preset.GetCoolingSetpoint().HasValue()) {
			preset.SetCoolingSetpoint(
				MakeOptional(EnforceCoolingSetpointLimits(preset.GetCoolingSetpoint().Value(), mEndpointId)));
		}
	}

	CHIP_ERROR ThermostatPresetsDelegate::ApplyPresetSetpoints(const PresetStructWithOwnedMembers &preset)
	{
		/*
		 * The server keeps the deadband between the heating and cooling setpoints by moving the other setpoint.
		 * If the preset setpoints respect the deadband, the final setpoints are the preset ones whatever the
		 * order.
		 */
		if (preset.GetHeatingSetpoint().HasValue()) {
			Status status = Attributes::OccupiedHeatingSetpoint::Set(mEndpointId,
										 preset.GetHeatingSetpoint().Value());
			VerifyOrReturnError(status == Status::Success, StatusIB(status).ToChipError(),
					    LOG_ERR("Failed to apply the preset heating setpoint"));
		}
		if (preset.GetCoolingSetpoint().HasValue()) {
			Status status = Attributes::OccupiedCoolingSetpoint::Set(mEndpointId,
										 preset.GetCoolingSetpoint().Value());
			VerifyOrReturnError(status == Status::Success, StatusIB(status).ToChipError(),
					    LOG_ERR("Failed to apply the preset cooling setpoint"));
		}
		return CHIP_NO_ERROR;
	}

	void ThermostatPresetsDelegate::ScheduleActivePresetNotification()
	{
		VerifyOrReturn(!mNotificationScheduled);

		mNotificationScheduled = true;
		CHIP_ERROR err = DeviceLayer::PlatformMgr().ScheduleWork(ActivePresetNotificationWork,
									 reinterpret_cast<intptr_t>(this));
		if (err != CHIP_NO_ERROR) {
			LOG_ERR("Failed to schedule the active preset notification (%" CHIP_ERROR_FORMAT ")",
				err.Format());
			mNotificationScheduled = false;
			NotifyActivePresetChange();
		}
	}

	void ThermostatPresetsDelegate::ActivePresetNotificationWork(intptr_t context)
	{
		auto *delegate = reinterpret_cast<ThermostatPresetsDelegate *>(context);

		delegate->mNotificationScheduled = false;
		delegate->NotifyActivePresetChange();
	}

	void ThermostatPresetsDelegate::NotifyActivePresetChange()
	{
		if (mReportedActivePresetHandle != mActivePresetHandle) {
			MatterReportingAttributeChangeCallback(mEndpointId, Thermostat::Id,
							       Attributes::ActivePresetHandle::Id);

			/* The server of this SDK version never generates the ActivePresetChange event. */
			uint32_t featureMap = 0;
			if (Attributes::FeatureMap::Get(mEndpointId, &featureMap) == Status::Success &&
			    BitMask<Feature>(featureMap).Has(Feature::kEvents)) {
				GenerateActivePresetChangeEvent(mEndpointId,
								MakeOptional(ToNullable(mReportedActivePresetHandle.Span())),
								ToNullable(mActivePresetHandle.Span()));
			}

			mReportedActivePresetHandle = mActivePresetHandle;
			LogActivePreset();
		}

		LogErrorOnFailure(SaveActivePresetHandle());
	}

	void ThermostatPresetsDelegate::MakeStorageKey(char *key, size_t keySize, const char *name) const
	{
		snprintf(key, keySize, "thermostat/%u/%s", mEndpointId, name);
	}

	CHIP_ERROR ThermostatPresetsDelegate::LoadPresets()
	{
		static uint8_t buffer[kPresetsStorageSize];
		char key[kStorageKeySize];
		size_t size = 0;

		MakeStorageKey(key, sizeof(key), kPresetsKeyName);
		ReturnErrorOnFailure(KeyValueStoreMgr().Get(key, buffer, sizeof(buffer), &size));

		TLV::TLVReader reader;
		TLV::TLVType outerType;
		reader.Init(buffer, size);
		ReturnErrorOnFailure(reader.Next(TLV::kTLVType_Array, TLV::AnonymousTag()));
		ReturnErrorOnFailure(reader.EnterContainer(outerType));

		/* Decode into the pending list, so that the presets are left untouched on error. */
		uint8_t count = 0;
		CHIP_ERROR err;
		while ((err = reader.Next()) == CHIP_NO_ERROR) {
			VerifyOrReturnError(count < kMaxPresets, CHIP_ERROR_INVALID_LIST_LENGTH);

			PresetStruct::DecodableType preset;
			ReturnErrorOnFailure(preset.Decode(reader));
			VerifyOrReturnError(!preset.presetHandle.IsNull(), CHIP_ERROR_INVALID_ARGUMENT);
			mPendingPresets[count++] = preset;
		}
		VerifyOrReturnError(err == CHIP_END_OF_TLV, err);
		ReturnErrorOnFailure(reader.ExitContainer(outerType));

		for (mPresetCount = 0; mPresetCount < count; mPresetCount++) {
			mPresets[mPresetCount] = mPendingPresets[mPresetCount];
		}
		mPendingPresetCount = 0;

		/* Add the built-in presets missing from the stored ones, for example after a firmware update. */
		const uint8_t storedCount = mPresetCount;
		for (const BuiltInPreset &builtIn : mConfig.builtInPresets) {
			const uint8_t handle[] = { builtIn.handle };
			if (FindPreset(ByteSpan(handle)) == nullptr && mPresetCount < kMaxPresets) {
				FillBuiltInPreset(mPresets[mPresetCount++], builtIn);
			}
		}
		if (mPresetCount != storedCount) {
			LogErrorOnFailure(SavePresets());
		}

		LOG_INF("Endpoint %u: loaded %u presets", mEndpointId, mPresetCount);
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::SavePresets()
	{
		static uint8_t buffer[kPresetsStorageSize];
		char key[kStorageKeySize];

		TLV::TLVWriter writer;
		TLV::TLVType outerType;
		writer.Init(buffer, sizeof(buffer));
		ReturnErrorOnFailure(writer.StartContainer(TLV::AnonymousTag(), TLV::kTLVType_Array, outerType));
		for (uint8_t i = 0; i < mPresetCount; i++) {
			ReturnErrorOnFailure(mPresets[i].Encode(writer, TLV::AnonymousTag()));
		}
		ReturnErrorOnFailure(writer.EndContainer(outerType));
		ReturnErrorOnFailure(writer.Finalize());

		MakeStorageKey(key, sizeof(key), kPresetsKeyName);
		return KeyValueStoreMgr().Put(key, buffer, writer.GetLengthWritten());
	}

	CHIP_ERROR ThermostatPresetsDelegate::LoadActivePresetHandle()
	{
		char key[kStorageKeySize];
		Handle handle;

		mActivePresetHandle.size = 0;
		mStoredActivePresetHandle.size = 0;

		MakeStorageKey(key, sizeof(key), kActivePresetHandleKeyName);
		ReturnErrorOnFailure(KeyValueStoreMgr().Get(key, handle.data, sizeof(handle.data), &handle.size));
		VerifyOrReturnError(!handle.IsNull(), CHIP_ERROR_INVALID_ARGUMENT);

		mActivePresetHandle = handle;
		mStoredActivePresetHandle = handle;
		return CHIP_NO_ERROR;
	}

	CHIP_ERROR ThermostatPresetsDelegate::SaveActivePresetHandle()
	{
		char key[kStorageKeySize];

		VerifyOrReturnError(mActivePresetHandle != mStoredActivePresetHandle, CHIP_NO_ERROR);

		MakeStorageKey(key, sizeof(key), kActivePresetHandleKeyName);
		if (mActivePresetHandle.IsNull()) {
			CHIP_ERROR err = KeyValueStoreMgr().Delete(key);
			VerifyOrReturnError(err == CHIP_NO_ERROR || err == CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND,
					    err);
		} else {
			ReturnErrorOnFailure(
				KeyValueStoreMgr().Put(key, mActivePresetHandle.data, mActivePresetHandle.size));
		}

		mStoredActivePresetHandle = mActivePresetHandle;
		return CHIP_NO_ERROR;
	}

} /* namespace Matter */
} /* namespace Nrf */
