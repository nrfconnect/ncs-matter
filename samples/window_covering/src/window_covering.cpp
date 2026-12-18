/*
 * Copyright (c) 2022 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "window_covering.h"
#include "pwm/pwm_device.h"

#include <dk_buttons_and_leds.h>

#include <lib/support/logging/CHIPLogging.h>
#include <platform/CHIPDeviceLayer.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(app, CONFIG_CHIP_APP_LOG_LEVEL);

using namespace ::chip;
using namespace ::chip::DeviceLayer;
using namespace chip::app::Clusters::WindowCovering;

namespace
{
#if defined(CONFIG_PWM)
static const struct pwm_dt_spec sLiftPwmDevice = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led1));
static const struct pwm_dt_spec sTiltPwmDevice = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led2));
#endif

static constexpr uint32_t sMoveTimeoutMs{ 200 };

WindowCoveringCluster *ClusterAtEndpoint(chip::EndpointId endpoint)
{
	return FindClusterOnEndpoint(endpoint);
}

} /* namespace */

WindowCovering::WindowCovering()
{
#if defined(CONFIG_PWM)
	if (mLiftIndicator.Init(&sLiftPwmDevice, 0, 255) != 0) {
		LOG_ERR("Cannot initialize the lift indicator");
	}
	if (mTiltIndicator.Init(&sTiltPwmDevice, 0, 255) != 0) {
		LOG_ERR("Cannot initialize the tilt indicator");
	}
#endif
}

void WindowCovering::DriveCurrentLiftPosition(intptr_t)
{
	auto *cluster = ClusterAtEndpoint(Endpoint());
	VerifyOrReturn(cluster != nullptr);

	NPercent100ths current = cluster->GetCurrentPositionLiftPercent100ths();
	NPercent100ths target = cluster->GetTargetPositionLiftPercent100ths();

	OperationalState state = ComputeOperationalState(target, current);
	UpdateOperationalStatus(MoveType::LIFT, state);

	chip::Percent100ths position = CalculateNextPosition(MoveType::LIFT);

	NPercent100ths positionToSet{};
	if (state == OperationalState::MovingUpOrOpen) {
		positionToSet.SetNonNull(position > target.Value() ? position : target.Value());
	} else if (state == OperationalState::MovingDownOrClose) {
		positionToSet.SetNonNull(position < target.Value() ? position : target.Value());
	} else {
		positionToSet.SetNonNull(current.Value());
	}

	LiftPositionSet(Endpoint(), positionToSet);

	/* assume single move completed */
	Instance().mInLiftMove = false;

	current = cluster->GetCurrentPositionLiftPercent100ths();

	if (!TargetCompleted(MoveType::LIFT, current, target)) {
		/* continue to move */
		StartTimer(MoveType::LIFT, sMoveTimeoutMs);
	} else {
		/* the OperationalStatus should indicate no-lift-movement after the target is completed */
		UpdateOperationalStatus(MoveType::LIFT, ComputeOperationalState(target, current));
	}
}

chip::Percent100ths WindowCovering::CalculateNextPosition(MoveType aMoveType)
{
	chip::Percent100ths percent100ths{};
	NPercent100ths current{};
	OperationalState opState{};

	auto *cluster = ClusterAtEndpoint(Endpoint());
	VerifyOrReturnValue(cluster != nullptr, percent100ths);

	if (aMoveType == MoveType::LIFT) {
		current = cluster->GetCurrentPositionLiftPercent100ths();
		opState = OperationalStateGet(Endpoint(), OperationalStatus::kLift);
	} else if (aMoveType == MoveType::TILT) {
		current = cluster->GetCurrentPositionTiltPercent100ths();
		opState = OperationalStateGet(Endpoint(), OperationalStatus::kTilt);
	}

	if (!current.IsNull()) {
		static constexpr auto sPercentDelta{ kWcPercent100thsMaxClosed / 20 };
		percent100ths = ComputePercent100thsStep(opState, current.Value(), sPercentDelta);
	} else {
		LOG_ERR("Cannot read the current position");
	}

	return percent100ths;
}

bool WindowCovering::TargetCompleted(MoveType aMoveType, NPercent100ths aCurrent, NPercent100ths aTarget)
{
	return (OperationalState::Stall == ComputeOperationalState(aTarget, aCurrent));
}

void WindowCovering::StartTimer(MoveType aMoveType, uint32_t aTimeoutMs)
{
	MoveType *moveType = chip::Platform::New<MoveType>();
	VerifyOrReturn(moveType != nullptr);

	*moveType = aMoveType;
	(void)chip::DeviceLayer::SystemLayer().StartTimer(chip::System::Clock::Milliseconds32(aTimeoutMs),
							  MoveTimerTimeoutCallback, reinterpret_cast<void *>(moveType));
}

void WindowCovering::MoveTimerTimeoutCallback(chip::System::Layer *systemLayer, void *appState)
{
	MoveType *moveType = reinterpret_cast<MoveType *>(appState);
	VerifyOrReturn(moveType != nullptr);

	if (*moveType == MoveType::LIFT) {
		CHIP_ERROR err =
			chip::DeviceLayer::PlatformMgr().ScheduleWork(WindowCovering::DriveCurrentLiftPosition);
		if (err != CHIP_NO_ERROR) {
			ChipLogError(NotSpecified, "ScheduleWork failed: %" CHIP_ERROR_FORMAT, err.Format());
		}
	} else if (*moveType == MoveType::TILT) {
		CHIP_ERROR err =
			chip::DeviceLayer::PlatformMgr().ScheduleWork(WindowCovering::DriveCurrentTiltPosition);
		if (err != CHIP_NO_ERROR) {
			ChipLogError(NotSpecified, "ScheduleWork failed: %" CHIP_ERROR_FORMAT, err.Format());
		}
	}

	chip::Platform::Delete(moveType);
}

void WindowCovering::DriveCurrentTiltPosition(intptr_t)
{
	auto *cluster = ClusterAtEndpoint(Endpoint());
	VerifyOrReturn(cluster != nullptr);

	NPercent100ths current = cluster->GetCurrentPositionTiltPercent100ths();
	NPercent100ths target = cluster->GetTargetPositionTiltPercent100ths();

	OperationalState state = ComputeOperationalState(target, current);
	UpdateOperationalStatus(MoveType::TILT, state);

	chip::Percent100ths position = CalculateNextPosition(MoveType::TILT);

	NPercent100ths positionToSet{};
	if (state == OperationalState::MovingUpOrOpen) {
		positionToSet.SetNonNull(position > target.Value() ? position : target.Value());
	} else if (state == OperationalState::MovingDownOrClose) {
		positionToSet.SetNonNull(position < target.Value() ? position : target.Value());
	} else {
		positionToSet.SetNonNull(current.Value());
	}

	TiltPositionSet(Endpoint(), positionToSet);

	/* assume single move completed */
	Instance().mInTiltMove = false;

	current = cluster->GetCurrentPositionTiltPercent100ths();

	if (!TargetCompleted(MoveType::TILT, current, target)) {
		/* continue to move */
		StartTimer(MoveType::TILT, sMoveTimeoutMs);
	} else {
		/* the OperationalStatus should indicate no-tilt-movement after the target is completed */
		UpdateOperationalStatus(MoveType::TILT, ComputeOperationalState(target, current));
	}
}

void WindowCovering::StartMove(MoveType aMoveType)
{
	switch (aMoveType) {
	case MoveType::LIFT:
		if (!mInLiftMove) {
			mInLiftMove = true;
			StartTimer(aMoveType, sMoveTimeoutMs);
		}
		break;
	case MoveType::TILT:
		if (!mInTiltMove) {
			mInTiltMove = true;
			StartTimer(aMoveType, sMoveTimeoutMs);
		}
		break;
	default:
		break;
	};
}

void WindowCovering::SetSingleStepTarget(OperationalState aDirection)
{
	UpdateOperationalStatus(mCurrentUIMoveType, aDirection);
	SetTargetPosition(aDirection, CalculateNextPosition(mCurrentUIMoveType));
}

void WindowCovering::UpdateOperationalStatus(MoveType aMoveType, OperationalState aDirection)
{
	switch (aMoveType) {
	case MoveType::LIFT:
		OperationalStateSet(Endpoint(), OperationalStatus::kLift, aDirection);
		break;
	case MoveType::TILT:
		OperationalStateSet(Endpoint(), OperationalStatus::kTilt, aDirection);
		break;
	case MoveType::NONE:
		break;
	default:
		break;
	}
}

void WindowCovering::SetTargetPosition(OperationalState aDirection, chip::Percent100ths aPosition)
{
	auto *cluster = ClusterAtEndpoint(Endpoint());
	VerifyOrReturn(cluster != nullptr);

	if (Instance().mCurrentUIMoveType == MoveType::LIFT) {
		cluster->SetTargetPositionLiftPercent100ths(chip::app::DataModel::MakeNullable(aPosition));
	} else if (Instance().mCurrentUIMoveType == MoveType::TILT) {
		cluster->SetTargetPositionTiltPercent100ths(chip::app::DataModel::MakeNullable(aPosition));
	}
}

void WindowCovering::PositionLEDUpdate(MoveType aMoveType)
{
#if defined(CONFIG_PWM)
	NPercent100ths currentPosition{};
	auto *cluster = ClusterAtEndpoint(Endpoint());
	VerifyOrReturn(cluster != nullptr);

	if (aMoveType == MoveType::LIFT) {
		currentPosition = cluster->GetCurrentPositionLiftPercent100ths();
		if (!currentPosition.IsNull()) {
			Instance().SetBrightness(MoveType::LIFT, currentPosition.Value());
		}
	} else if (aMoveType == MoveType::TILT) {
		currentPosition = cluster->GetCurrentPositionTiltPercent100ths();
		if (!currentPosition.IsNull()) {
			Instance().SetBrightness(MoveType::TILT, currentPosition.Value());
		}
	}
#endif
}

void WindowCovering::SetBrightness(MoveType aMoveType, uint16_t aPosition)
{
#if defined(CONFIG_PWM)
	uint8_t brightness = PositionToBrightness(aPosition, aMoveType);
	if (aMoveType == MoveType::LIFT) {
		mLiftIndicator.InitiateAction(Nrf::PWMDevice::LEVEL_ACTION, 0, &brightness);
	} else if (aMoveType == MoveType::TILT) {
		mTiltIndicator.InitiateAction(Nrf::PWMDevice::LEVEL_ACTION, 0, &brightness);
	}
#endif
}

uint8_t WindowCovering::PositionToBrightness(uint16_t aPosition, MoveType aMoveType)
{
#if defined(CONFIG_PWM)
	AbsoluteLimits pwmLimits{};

	if (aMoveType == MoveType::LIFT) {
		pwmLimits.open = mLiftIndicator.GetMinLevel();
		pwmLimits.closed = mLiftIndicator.GetMaxLevel();
	} else if (aMoveType == MoveType::TILT) {
		pwmLimits.open = mTiltIndicator.GetMinLevel();
		pwmLimits.closed = mTiltIndicator.GetMaxLevel();
	}

	return Percent100thsToValue(pwmLimits, aPosition);
#else
	return 0;
#endif
}

void WindowCovering::SchedulePostAttributeChange(chip::EndpointId aEndpoint, chip::AttributeId aAttributeId)
{
	AttributeUpdateData *data = chip::Platform::New<AttributeUpdateData>();
	VerifyOrReturn(data != nullptr);

	data->mEndpoint = aEndpoint;
	data->mAttributeId = aAttributeId;

	CHIP_ERROR err =
		chip::DeviceLayer::PlatformMgr().ScheduleWork(DoPostAttributeChange, reinterpret_cast<intptr_t>(data));
	if (err != CHIP_NO_ERROR) {
		chip::Platform::Delete(data);
		ChipLogError(NotSpecified, "ScheduleWork failed: %" CHIP_ERROR_FORMAT, err.Format());
	}
}

void WindowCovering::DoPostAttributeChange(intptr_t aArg)
{
	AttributeUpdateData *data = reinterpret_cast<AttributeUpdateData *>(aArg);
	VerifyOrReturn(data != nullptr);

	PostAttributeChange(data->mEndpoint, data->mAttributeId);

	chip::Platform::Delete(data);
}
