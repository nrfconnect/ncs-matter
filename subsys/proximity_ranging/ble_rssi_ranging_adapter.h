/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include "proximity_ranging.h"

#include <app/clusters/proximity-ranging-server/RangingAdapter.h>
#include <ble/Ble.h>
#include <lib/core/CHIPPersistentStorageDelegate.h>
#include <system/SystemLayer.h>

#include <zephyr/bluetooth/bluetooth.h>

#include <array>
#include <cstdint>
#include <functional>

namespace Nrf
{
namespace Matter
{
	/**
	 * @brief Matter Proximity Ranging adapter for the BLE Beacon RSSI technology, scanning role only.
	 *
	 * Passively scans, without a connection, for the beacons (UUID 0xFFF6, OpCode 0x02) of the peer selected by
	 * StartRangingRequest, verifies them with the session key and reports the RSSI as the RangingResult. Applications
	 * use it through Nrf::Matter::InitProximityRanging(). All methods must be called from the Matter thread.
	 */
	class BleRssiRangingAdapter : public chip::app::Clusters::ProximityRanging::RangingAdapter {
	public:
		using Measurement = ProximityMeasurement;
		using MeasurementObserver = ProximityMeasurementCallback;

		/**
		 * @param storage Persistent storage used to keep the BLEDeviceID of this device.
		 */
		explicit BleRssiRangingAdapter(chip::PersistentStorageDelegate &storage);
		~BleRssiRangingAdapter() override = default;

		/** @brief Load (or generate and persist) the BLEDeviceID. Must be called before the cluster is initialized. */
		CHIP_ERROR Init();

		void SetMeasurementObserver(MeasurementObserver observer) { mObserver = std::move(observer); }

		/* RangingAdapter interface */
		chip::app::Clusters::ProximityRanging::RangingTechEnum GetTechnology() const override;
		chip::app::Clusters::ProximityRanging::Structs::RangingCapabilitiesStruct::Type GetCapabilities() const override;
		chip::Protocols::InteractionModel::ClusterStatusCode
		PrepareSession(uint8_t sessionId, const chip::app::Clusters::ProximityRanging::StartSessionParams &params) override;
		CHIP_ERROR StartSession(uint8_t sessionId) override;
		CHIP_ERROR StopSession(uint8_t sessionId) override;
		void StopAllSessions() override;
		CHIP_ERROR GetActiveSessionIds(chip::Span<uint8_t> &sessionIds) override;
		std::optional<uint64_t> GetDeviceId() override { return mDeviceId; }

	private:
		static constexpr size_t kKeyLength = 16;

		struct Session {
			bool used = false;
			bool armed = false; /* A ranging instance is being measured. */
			uint8_t id = 0;
			int64_t requestTimeMs = 0; /* Uptime at the StartRangingRequest, for TimeOfMeasurementOffset. */
			uint64_t peerBleDeviceId = 0;
			std::array<uint8_t, kKeyLength> key = {};
			bool haveCounter = false;
			uint16_t lastCounter = 0;
			int32_t rssiSum = 0;
			uint16_t beacons = 0;
			int8_t txPower = 0;
			BleRssiRangingAdapter *owner = nullptr;
		};

		static void ScanCallback(const bt_addr_le_t *addr, int8_t rssi, uint8_t advType, struct net_buf_simple *buf);
		static void ProcessPendingWork(intptr_t arg);
		static void InstanceTimerExpired(chip::System::Layer *layer, void *appState);

		bool StartScan();
		void ProcessPending();
		void HandleBeacon(const chip::Ble::ChipBLEProximityRangingIdentificationInfo &beacon, int8_t rssi);
		void FinishInstance(Session &session);
		void EndSession(Session &session, chip::app::Clusters::ProximityRanging::RangingSessionStatusEnum status);
		Session *Find(uint8_t sessionId);
		size_t ActiveSessions() const;

		chip::PersistentStorageDelegate &mStorage;
		uint64_t mDeviceId = 0;
		MeasurementObserver mObserver;
		std::array<Session, CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI_MAX_SESSIONS> mSessions;
	};

} /* namespace Matter */
} /* namespace Nrf */
