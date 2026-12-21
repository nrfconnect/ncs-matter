/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "ble_rssi_ranging_adapter.h"

#include <app/clusters/proximity-ranging-server/BleRssiRangingHelpers.h>
#include <crypto/CHIPCryptoPAL.h>
#include <lib/support/CodeUtils.h>
#include <platform/CHIPDeviceLayer.h>

#include <cmath>
#include <cstring>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(ble_rssi_ranging, CONFIG_MATTER_PROXIMITY_RANGING_LOG_LEVEL);

using namespace chip;
using namespace chip::app::Clusters::ProximityRanging;
using namespace Nrf::Matter;
using chip::Protocols::InteractionModel::ClusterStatusCode;

namespace
{
constexpr uint16_t kMatterBeaconUuid16 = 0xFFF6;
constexpr uint8_t kProximityRangingOpCode = Ble::ChipBLEProximityRangingIdentificationInfo::kOpCode;
constexpr uint16_t kCounterExhausted = 0xFFFF;
constexpr int8_t kMinTxPowerDbm = -20;
constexpr int8_t kMaxTxPowerDbm = 27;

/* Beacon format of the connectedhomeip SDK: 21 bytes, big-endian counter and HMAC input. */
struct QueueItem {
	Ble::ChipBLEProximityRangingIdentificationInfo beacon;
	bool valid;
	int8_t rssi;
};

K_MSGQ_DEFINE(sBeaconQueue, sizeof(QueueItem), 8, 4);
atomic_t sWorkPending;
BleRssiRangingAdapter *sInstance;

/* Rough log-distance path loss model (40 dB at 1 m, exponent 2). */
uint16_t EstimateDistanceCm(int rssi, int txPower)
{
	float cm = 100.0f * powf(10.0f, (static_cast<float>(txPower - rssi) - 40.0f) / 20.0f);

	return cm >= 65535.0f ? 65535 : static_cast<uint16_t>(cm);
}
} /* namespace */

BleRssiRangingAdapter::BleRssiRangingAdapter(PersistentStorageDelegate &storage) : mStorage(storage)
{
	for (auto &s : mSessions) {
		s.owner = this;
	}
}

CHIP_ERROR BleRssiRangingAdapter::Init()
{
	sInstance = this;
	return BleRssi::RetrieveGenerateBleDeviceId(mStorage, mDeviceId);
}

RangingTechEnum BleRssiRangingAdapter::GetTechnology() const
{
	return RangingTechEnum::kBLEBeaconRSSIRanging;
}

Structs::RangingCapabilitiesStruct::Type BleRssiRangingAdapter::GetCapabilities() const
{
	Structs::RangingCapabilitiesStruct::Type capabilities = {};

	capabilities.technology = RangingTechEnum::kBLEBeaconRSSIRanging;
	capabilities.frequencyBand = BitMask<RadioBandBitmap>(RadioBandBitmap::k2g4);
	capabilities.bandwidth =
		BitMask<RangingBandwidthBitmap>(RangingBandwidthBitmap::k1MHz, RangingBandwidthBitmap::k2MHz);
	/* Only the scanning (initiator) role is implemented. */
	capabilities.supportedRangingRoles =
		BitMask<RangingRoleSupportBitmap>(RangingRoleSupportBitmap::kInitiatorSupport);
	capabilities.RDRCapability = RDRCapabilityEnum::kNoRDR;
	capabilities.periodicRangingSupport = true;
	capabilities.maxConcurrentSessions.SetValue(CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI_MAX_SESSIONS);

	return capabilities;
}

ClusterStatusCode BleRssiRangingAdapter::PrepareSession(uint8_t sessionId, const StartSessionParams &params)
{
	using Protocols::InteractionModel::Status;
	const auto kInfeasible = ClusterStatusCode::ClusterSpecificFailure(StatusCodeEnum::kRejectedInfeasibleRanging);

	if (params.technology != RangingTechEnum::kBLEBeaconRSSIRanging || !params.bleRoleConfig.has_value()) {
		return kInfeasible;
	}

	const auto &cfg = *params.bleRoleConfig;

	if (cfg.role != RangingRoleEnum::kBLEScanningRole) {
		LOG_WRN("Only the BLE scanning role is supported");
		return kInfeasible;
	}
	if (cfg.BLERBCSecurityMode != BLERBCSecurityModeEnum::kBLEDeviceIDObfuscation || !cfg.sessionKey.HasValue() ||
	    cfg.sessionKey.Value().size() != kKeyLength || cfg.peerBLEDeviceID == BleRssi::kInvalidBleDeviceId) {
		LOG_WRN("Unsupported security mode or invalid session key / peer BLE device ID");
		return kInfeasible;
	}
	if (Find(sessionId) != nullptr) {
		return ClusterStatusCode(Status::Failure);
	}

	Session *slot = nullptr;

	for (auto &s : mSessions) {
		if (!s.used) {
			slot = &s;
			break;
		}
	}
	if (slot == nullptr) {
		return ClusterStatusCode::ClusterSpecificFailure(StatusCodeEnum::kBusySessionCapacityReached);
	}

	*slot = Session{};
	slot->owner = this;
	slot->used = true;
	slot->id = sessionId;
	slot->requestTimeMs = k_uptime_get();
	slot->peerBleDeviceId = cfg.peerBLEDeviceID;
	memcpy(slot->key.data(), cfg.sessionKey.Value().data(), kKeyLength);

	if (ActiveSessions() == 1 && !StartScan()) {
		*slot = Session{};
		return ClusterStatusCode::ClusterSpecificFailure(StatusCodeEnum::kBusyTryAgainLater);
	}

	LOG_INF("Ranging session %u prepared (peer BLE device ID 0x%016llx)", sessionId,
		static_cast<unsigned long long>(cfg.peerBLEDeviceID));
	return ClusterStatusCode(Status::Success);
}

CHIP_ERROR BleRssiRangingAdapter::StartSession(uint8_t sessionId)
{
	Session *s = Find(sessionId);

	VerifyOrReturnError(s != nullptr, CHIP_ERROR_NOT_FOUND);
	VerifyOrReturnError(!s->armed, CHIP_ERROR_BUSY);

	s->armed = true;
	s->rssiSum = 0;
	s->beacons = 0;

	CHIP_ERROR err = DeviceLayer::SystemLayer().StartTimer(
		System::Clock::Milliseconds32(CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI_MEASUREMENT_WINDOW_MS),
		InstanceTimerExpired, s);

	if (err != CHIP_NO_ERROR) {
		s->armed = false;
	}
	return err;
}

CHIP_ERROR BleRssiRangingAdapter::StopSession(uint8_t sessionId)
{
	Session *s = Find(sessionId);

	VerifyOrReturnError(s != nullptr, CHIP_ERROR_NOT_FOUND);
	EndSession(*s, RangingSessionStatusEnum::kSessionStoppedByRequest);
	return CHIP_NO_ERROR;
}

void BleRssiRangingAdapter::StopAllSessions()
{
	for (auto &s : mSessions) {
		if (s.used) {
			EndSession(s, RangingSessionStatusEnum::kSessionStoppedByRequest);
		}
	}
}

CHIP_ERROR BleRssiRangingAdapter::GetActiveSessionIds(Span<uint8_t> &sessionIds)
{
	size_t count = ActiveSessions();

	VerifyOrReturnError(sessionIds.size() >= count, CHIP_ERROR_BUFFER_TOO_SMALL);

	size_t i = 0;

	for (const auto &s : mSessions) {
		if (s.used) {
			sessionIds[i++] = s.id;
		}
	}
	sessionIds.reduce_size(i);
	return CHIP_NO_ERROR;
}

BleRssiRangingAdapter::Session *BleRssiRangingAdapter::Find(uint8_t sessionId)
{
	for (auto &s : mSessions) {
		if (s.used && s.id == sessionId) {
			return &s;
		}
	}
	return nullptr;
}

size_t BleRssiRangingAdapter::ActiveSessions() const
{
	size_t count = 0;

	for (const auto &s : mSessions) {
		count += s.used ? 1 : 0;
	}
	return count;
}

void BleRssiRangingAdapter::EndSession(Session &session, RangingSessionStatusEnum status)
{
	const uint8_t id = session.id;

	DeviceLayer::SystemLayer().CancelTimer(InstanceTimerExpired, &session);
	session = Session{};
	session.owner = this;

	if (ActiveSessions() == 0) {
		bt_le_scan_stop();
	}

	LOG_INF("Ranging session %u ended (status %u)", id, static_cast<unsigned>(status));
	if (mCallback != nullptr) {
		mCallback->OnRangingSessionStopped(id, status);
	}
}

/* Extracts the Proximity Ranging service data (UUID 0xFFF6, OpCode 0x02). */
static bool ParseAdvertisingData(struct bt_data *data, void *userData)
{
	auto *item = static_cast<QueueItem *>(userData);

	if (data->type == BT_DATA_SVC_DATA16 && data->data_len >= 2 + sizeof(item->beacon) &&
	    sys_get_le16(data->data) == kMatterBeaconUuid16 && data->data[2] == kProximityRangingOpCode) {
		memcpy(&item->beacon, &data->data[2], sizeof(item->beacon));
		item->valid = true;
		return false; /* Stop parsing. */
	}
	return true;
}

/* Bluetooth RX thread: only queue the beacon, all processing is done in the Matter thread. */
void BleRssiRangingAdapter::ScanCallback(const bt_addr_le_t *addr, int8_t rssi, uint8_t advType,
					 struct net_buf_simple *buf)
{
	QueueItem item = { .valid = false, .rssi = rssi };

	bt_data_parse(buf, ParseAdvertisingData, &item);
	if (!item.valid || k_msgq_put(&sBeaconQueue, &item, K_NO_WAIT) != 0) {
		return; /* Not a beacon, or the queue is full and the next beacon will be used. */
	}

	if (atomic_set(&sWorkPending, 1) == 0) {
		if (DeviceLayer::PlatformMgr().ScheduleWork(ProcessPendingWork, 0) != CHIP_NO_ERROR) {
			atomic_set(&sWorkPending, 0);
		}
	}
}

bool BleRssiRangingAdapter::StartScan()
{
	/* Duplicates are not filtered: every beacon carries an RSSI sample. */
	struct bt_le_scan_param param = {
		.type = BT_LE_SCAN_TYPE_PASSIVE,
		.options = BT_LE_SCAN_OPT_NONE,
		.interval = BT_GAP_MS_TO_SCAN_INTERVAL(CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI_SCAN_INTERVAL_MS),
		.window = BT_GAP_MS_TO_SCAN_INTERVAL(CONFIG_MATTER_PROXIMITY_RANGING_BLE_RSSI_SCAN_WINDOW_MS),
	};
	int err = bt_le_scan_start(&param, ScanCallback);

	if (err != 0 && err != -EALREADY) {
		LOG_ERR("Starting the BLE scanner failed (err %d)", err);
		return false;
	}
	return true;
}

void BleRssiRangingAdapter::ProcessPendingWork(intptr_t arg)
{
	atomic_set(&sWorkPending, 0);
	if (sInstance != nullptr) {
		sInstance->ProcessPending();
	}
}

void BleRssiRangingAdapter::ProcessPending()
{
	QueueItem item;

	while (k_msgq_get(&sBeaconQueue, &item, K_NO_WAIT) == 0) {
		HandleBeacon(item.beacon, item.rssi);
	}
}

void BleRssiRangingAdapter::HandleBeacon(const Ble::ChipBLEProximityRangingIdentificationInfo &beacon, int8_t rssi)
{
	const uint16_t counter = beacon.GetMsgCounter();
	const int8_t txPower = beacon.GetTxPower();

	for (auto &s : mSessions) {
		if (!s.used) {
			continue;
		}

		if (BleRssi::DecodeBeaconPayload(beacon, s.peerBleDeviceId, ByteSpan(s.key.data(), s.key.size())) !=
		    CHIP_NO_ERROR) {
			continue;
		}

		/* Replay protection: discard counters lower than the last accepted one. */
		if (s.haveCounter && counter < s.lastCounter) {
			LOG_DBG("Session %u: replayed beacon (counter %u < %u)", s.id, counter, s.lastCounter);
			return;
		}
		s.haveCounter = true;
		s.lastCounter = counter;

		if (s.armed) {
			s.rssiSum += rssi;
			s.beacons++;
			s.txPower = txPower;
		}

		LOG_DBG("Session %u: verified beacon counter %u RSSI %d dBm Tx %d dBm", s.id, counter, rssi, txPower);

		if (counter == kCounterExhausted) {
			LOG_WRN("Session %u: BLERBCMessageCounter exhausted, terminating the session", s.id);
			EndSession(s, RangingSessionStatusEnum::kSessionFailed);
		}
		return;
	}
}

void BleRssiRangingAdapter::InstanceTimerExpired(System::Layer *, void *appState)
{
	auto *session = static_cast<Session *>(appState);

	session->owner->FinishInstance(*session);
}

void BleRssiRangingAdapter::FinishInstance(Session &session)
{
	if (!session.used || !session.armed) {
		return;
	}
	session.armed = false;

	if (session.beacons == 0) {
		LOG_DBG("Session %u: no verified beacon of the peer in the measurement window", session.id);
		return;
	}

	int rssi = static_cast<int>(lroundf(static_cast<float>(session.rssiSum) / session.beacons));
	uint16_t distanceCm = EstimateDistanceCm(rssi, session.txPower);

	Measurement m = { .sessionId = session.id,
			  .peerBleDeviceId = session.peerBleDeviceId,
			  .rssi = static_cast<int8_t>(rssi),
			  .txPower = session.txPower,
			  .beacons = session.beacons,
			  .distanceCm = distanceCm };

	if (mCallback != nullptr) {
		Structs::RangingMeasurementDataStruct::Type data{};

		data.BLEDeviceID.SetValue(session.peerBleDeviceId);
		data.distance.SetNonNull(distanceCm);
		/* No absolute time: report the offset from the StartRangingRequest in seconds. */
		data.timeOfMeasurementOffset.SetValue(
			static_cast<uint32_t>((k_uptime_get() - session.requestTimeMs) / MSEC_PER_SEC));
		/* A TxPower outside the range allowed by the specification is reported as null. */
		data.rssi.Emplace().SetNonNull(m.rssi);
		if (m.txPower >= kMinTxPowerDbm && m.txPower <= kMaxTxPowerDbm) {
			data.txPower.Emplace().SetNonNull(m.txPower);
		} else {
			data.txPower.Emplace().SetNull();
		}
		mCallback->OnMeasurementData(session.id, data);
	}

	if (mObserver) {
		mObserver(m);
	}
}
