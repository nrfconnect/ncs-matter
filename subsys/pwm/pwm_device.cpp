/*
 * Copyright (c) 2022 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include <algorithm>

#include "pwm_device.h"

#ifdef CONFIG_MATTER_IO_SHELL
#include "board/io_shell.h"
#endif

#include <lib/support/CodeUtils.h>

#include <zephyr/drivers/pwm.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(app, CONFIG_CHIP_APP_LOG_LEVEL);

namespace Nrf
{

int PWMDevice::Init(const pwm_dt_spec *aPWMDevice, uint8_t aMinLevel, uint8_t aMaxLevel, uint8_t aDefaultLevel)
{
	mState = kState_On;
	mMinLevel = aMinLevel;
	mMaxLevel = aMaxLevel;
	mLevel = aDefaultLevel;
	mPwmDevice = aPWMDevice;

	if (!device_is_ready(mPwmDevice->dev)) {
		LOG_ERR("PWM device %s is not ready", mPwmDevice->dev->name);
		return -ENODEV;
	}

	Set(false);
	return 0;
}

void PWMDevice::SetCallbacks(PWMCallback aActionInitiatedClb, PWMCallback aActionCompletedClb)
{
	mActionInitiatedClb = aActionInitiatedClb;
	mActionCompletedClb = aActionCompletedClb;
}

bool PWMDevice::InitiateAction(Action_t aAction, int32_t aActor, uint8_t *aValue)
{
	/* TODO: this function is called InitiateAction because we want to implement some features such as ramping up
	 * here. */
	bool action_initiated = false;
	State_t new_state;

	/* Initiate On/Off Action only when the previous one is complete. */
	if (mState == kState_Off && aAction == ON_ACTION) {
		action_initiated = true;
		new_state = kState_On;
	} else if (mState == kState_On && aAction == OFF_ACTION) {
		action_initiated = true;
		new_state = kState_Off;
	} else if (aAction == LEVEL_ACTION && *aValue != mLevel) {
		action_initiated = true;
		if (*aValue == 0) {
			new_state = kState_Off;
		} else {
			new_state = kState_On;
		}
	}

	if (action_initiated) {
		if (mActionInitiatedClb) {
			mActionInitiatedClb(aAction, aActor);
		}

		if (aAction == ON_ACTION || aAction == OFF_ACTION) {
			Set(new_state == kState_On);
		} else if (aAction == LEVEL_ACTION) {
			mState = new_state;
			SetLevel(*aValue);
		}

		if (mActionCompletedClb) {
			mActionCompletedClb(aAction, aActor);
		}
	}

	return action_initiated;
}

void PWMDevice::SetLevel(uint8_t aLevel)
{
	LOG_DBG("Setting brightness level to %u", aLevel);
	mLevel = aLevel;
	ApplyLevel();
}

void PWMDevice::Set(bool aOn)
{
	mState = aOn ? kState_On : kState_Off;
	ApplyLevel();
}

void PWMDevice::SuppressOutput()
{
#if defined(CONFIG_MATTER_IO_SHELL)
	IOShell::SetPwm(mPwmDevice, mPwmDevice->period, 0);
#else
	pwm_set_dt(mPwmDevice, mPwmDevice->period, 0);
#endif
}

void PWMDevice::ApplyLevel()
{
	const uint8_t maxEffectiveLevel = mMaxLevel - mMinLevel;
	const uint8_t effectiveLevel =
		mState == kState_On ? std::min<uint8_t>(mLevel - mMinLevel, maxEffectiveLevel) : 0;

	const uint32_t pulse = static_cast<uint32_t>(static_cast<const uint64_t>(mPwmDevice->period) *
						     effectiveLevel / maxEffectiveLevel);

#if defined(CONFIG_MATTER_IO_SHELL)
	IOShell::SetPwm(mPwmDevice, mPwmDevice->period, pulse);
#else
	pwm_set_dt(mPwmDevice, mPwmDevice->period, pulse);
#endif
}

} /* namespace Nrf */
