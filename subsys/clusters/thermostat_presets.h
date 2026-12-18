/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include <app/clusters/thermostat-server/ThermostatDelegate.h>
#include <lib/support/Span.h>

namespace Nrf
{
namespace Matter
{
	/**
	 * @brief Complete implementation of the Presets (PRES) feature of the Thermostat cluster.
	 *
	 * The Thermostat cluster server of the Matter SDK delegates the storage of the presets to the application and
	 * leaves several parts of the feature to it. This delegate implements them:
	 *
	 * - PresetTypes, NumberOfPresets, Presets and ActivePresetHandle attributes.
	 * - Editing of the Presets attribute through atomic writes (AtomicRequest), with allocation of unique preset
	 *   handles for new presets.
	 * - Clamping of the preset setpoints to the setpoint limits, which the server does not do.
	 * - Application of the preset setpoints to OccupiedHeatingSetpoint and OccupiedCoolingSetpoint when a preset
	 *   becomes active, which the server does not do.
	 * - Reporting of the Presets and ActivePresetHandle attributes, and generation of the ActivePresetChange event
	 *   when the Events feature is enabled, only when the value changes.
	 * - Storage of the presets and of the active preset in the Matter key-value store. It is erased on factory
	 *   reset, which restores the built-in presets.
	 *
	 * Thermostat Suggestions and Matter Schedule Configuration are not supported: the delegate reports no
	 * suggestions and no schedule types.
	 *
	 * The delegate must outlive the Matter stack, for example as a static object: it schedules work on the
	 * Matter thread.
	 *
	 * Usage:
	 * 1. Create one delegate per Thermostat endpoint, with the supported preset types and the built-in presets.
	 * 2. Call Init() from emberAfThermostatClusterInitCallback(). It loads the stored presets and registers the
	 *    delegate with the Thermostat server.
	 * 3. Call RestoreActivePreset() once the Matter server is initialized, with the Matter stack lock held.
	 */
	class ThermostatPresetsDelegate : public chip::app::Clusters::Thermostat::Delegate {
	public:
		/** Maximum number of presets of one delegate, set by CONFIG_MATTER_THERMOSTAT_PRESETS_MAX. */
		static constexpr uint8_t kMaxPresets = CONFIG_MATTER_THERMOSTAT_PRESETS_MAX;

		/** Built-in preset, that a client can modify but not remove. */
		struct BuiltInPreset {
			/** Preset handle, unique among the built-in presets. Handles of new presets are 1 byte long. */
			uint8_t handle;
			chip::app::Clusters::Thermostat::PresetScenarioEnum scenario;
			/** Name, or nullptr. Only allowed if the preset type of the scenario supports names. */
			const char *name;
			/** Setpoints in 0.01°C. Set only the setpoints of the supported features (Heating, Cooling). */
			chip::Optional<int16_t> heatingSetpoint;
			chip::Optional<int16_t> coolingSetpoint;
		};

		struct Config {
			/** Supported preset types: one entry per scenario, as the server only checks the first match. */
			chip::Span<const chip::app::Clusters::Thermostat::Structs::PresetTypeStruct::Type> presetTypes;
			chip::Span<const BuiltInPreset> builtInPresets;
			/** Time given to a client to edit the Presets attribute in an atomic write. */
			uint16_t atomicWriteTimeoutMs = 3000;
		};

		explicit ThermostatPresetsDelegate(const Config &config) : mConfig(config) {}

		/**
		 * @brief Loads the stored presets and registers the delegate with the Thermostat server.
		 *
		 * Falls back to the built-in presets if nothing is stored or the stored data cannot be decoded.
		 * Call it from emberAfThermostatClusterInitCallback().
		 */
		CHIP_ERROR Init(chip::EndpointId endpoint);

		/**
		 * @brief Applies the setpoints of the stored active preset.
		 *
		 * The setpoints are stored by the application, if at all, so they are applied again at boot.
		 * Call it once the Matter server is initialized, with the Matter stack lock held.
		 */
		void RestoreActivePreset();

		/** @brief Prints the active preset to the log. */
		void LogActivePreset();

		/* Presets */
		std::optional<chip::System::Clock::Milliseconds16>
		GetMaxAtomicWriteTimeout(chip::AttributeId attributeId) override;
		CHIP_ERROR GetPresetTypeAtIndex(
			size_t index,
			chip::app::Clusters::Thermostat::Structs::PresetTypeStruct::Type &presetType) override;
		uint8_t GetNumberOfPresets() override;
		CHIP_ERROR GetPresetAtIndex(size_t index,
					    chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers &preset) override;
		CHIP_ERROR
		GetActivePresetHandle(chip::app::DataModel::Nullable<chip::MutableByteSpan> &activePresetHandle) override;
		CHIP_ERROR
		SetActivePresetHandle(const chip::app::DataModel::Nullable<chip::ByteSpan> &newActivePresetHandle) override;
		void InitializePendingPresets() override;
		CHIP_ERROR AppendToPendingPresetList(
			const chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers &preset) override;
		CHIP_ERROR
		GetPendingPresetAtIndex(size_t index,
					chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers &preset) override;
		CHIP_ERROR CommitPendingPresets() override;
		void ClearPendingPresetList() override;

		/* Thermostat Suggestions: not supported */
		uint8_t GetMaxThermostatSuggestions() override { return 0; }
		uint8_t GetNumberOfThermostatSuggestions() override { return 0; }
		CHIP_ERROR GetThermostatSuggestionAtIndex(
			size_t index,
			chip::app::Clusters::Thermostat::ThermostatSuggestionStructWithOwnedMembers &suggestion) override
		{
			return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
		}
		void GetCurrentThermostatSuggestion(
			chip::app::DataModel::Nullable<
				chip::app::Clusters::Thermostat::ThermostatSuggestionStructWithOwnedMembers>
				&currentSuggestion) override
		{
			currentSuggestion.SetNull();
		}
		chip::app::DataModel::Nullable<
			chip::app::Clusters::Thermostat::ThermostatSuggestionNotFollowingReasonBitmap>
		GetThermostatSuggestionNotFollowingReason() override
		{
			return chip::app::DataModel::NullNullable;
		}
		CHIP_ERROR AppendToThermostatSuggestionsList(
			const chip::app::Clusters::Thermostat::Structs::ThermostatSuggestionStruct::Type &suggestion) override
		{
			return CHIP_ERROR_NOT_IMPLEMENTED;
		}
		CHIP_ERROR RemoveFromThermostatSuggestionsList(size_t indexToRemove) override
		{
			return CHIP_ERROR_NOT_IMPLEMENTED;
		}
		CHIP_ERROR GetUniqueID(uint8_t &uniqueID) override { return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED; }
		CHIP_ERROR ReEvaluateCurrentSuggestion() override { return CHIP_NO_ERROR; }

		/* Matter Schedule Configuration: not supported */
		CHIP_ERROR GetScheduleTypeAtIndex(
			size_t index,
			chip::app::Clusters::Thermostat::Structs::ScheduleTypeStruct::Type &scheduleType) override
		{
			return CHIP_ERROR_PROVIDER_LIST_EXHAUSTED;
		}

	private:
		/* Active preset handle. Handles are never empty, so a size of 0 means null. */
		struct Handle {
			uint8_t data[chip::app::Clusters::Thermostat::kPresetHandleSize];
			size_t size = 0;

			chip::ByteSpan Span() const { return chip::ByteSpan(data, size); }
			bool IsNull() const { return size == 0; }
			bool operator==(const Handle &other) const { return Span().data_equal(other.Span()); }
			bool operator!=(const Handle &other) const { return !(*this == other); }
			CHIP_ERROR Set(const chip::app::DataModel::Nullable<chip::ByteSpan> &handle);
		};

		bool IsConfigValid() const;
		void InitializeBuiltInPresets();
		const chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers *
		FindPreset(const chip::ByteSpan &handle) const;
		bool IsHandleInUse(uint8_t handle) const;
		void EnforceSetpointLimits(chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers &preset) const;
		CHIP_ERROR ApplyPresetSetpoints(const chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers &preset);
		void ScheduleActivePresetNotification();
		static void ActivePresetNotificationWork(intptr_t context);
		void NotifyActivePresetChange();

		CHIP_ERROR LoadPresets();
		CHIP_ERROR SavePresets();
		CHIP_ERROR LoadActivePresetHandle();
		CHIP_ERROR SaveActivePresetHandle();
		void MakeStorageKey(char *key, size_t keySize, const char *name) const;

		const Config mConfig;

		chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers mPresets[kMaxPresets];
		chip::app::Clusters::Thermostat::PresetStructWithOwnedMembers mPendingPresets[kMaxPresets];
		uint8_t mPresetCount = 0;
		uint8_t mPendingPresetCount = 0;

		Handle mActivePresetHandle;
		/* Copy of the stored active preset handle, to avoid useless flash writes. */
		Handle mStoredActivePresetHandle;
		/* Active preset handle last reported to the subscribers. */
		Handle mReportedActivePresetHandle;
		/* Set while the notification of an active preset change is scheduled. */
		bool mNotificationScheduled = false;
	};

} /* namespace Matter */
} /* namespace Nrf */
