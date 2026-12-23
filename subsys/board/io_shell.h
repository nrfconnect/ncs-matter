/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#pragma once

#include <cstdint>
#include <zephyr/sys/util.h>

#include <dk_buttons_and_leds.h>

#if defined(CONFIG_PWM)
#include <zephyr/drivers/pwm.h>
#endif

namespace Nrf
{
namespace IOShell
{

/**
 * @brief Initialize the shell module.
 *
 * @note Must be called after @c dk_buttons_init.
 *
 * @param[in] handler Button handler invoked on simulated button events.
 */
void Init(button_handler_t handler);

/**
 * @brief Get the state of buttons, including simulated presses.
 *
 * @return Bitmask of pressed buttons, as returned by @c dk_get_buttons.
 */
uint32_t GetButtons();

/**
 * @brief Set the state of an LED and record the change.
 *
 * @note Use this function instead of @c dk_set_led, so that LED changes are
 *       visible to the shell module.
 *
 * @param[in] ledIdx Index of the LED.
 * @param[in] val    Value for the LED: 1 - turn on, 0 - turn off.
 *
 * @return Same as @c dk_set_led.
 */
int SetLed(uint8_t ledIdx, uint32_t val);

#if defined(CONFIG_PWM)
/**
 * @brief Set a PWM LED and record the change.
 *
 * @note Use this function instead of @c pwm_set_dt, so that PWM LED changes are
 *       visible to the shell module. Only the PWM LEDs from the @c pwmleds
 *       devicetree node are recorded. The PWM LED is on if the pulse width is
 *       greater than 0.
 *
 * @param[in] spec   PWM specification of the LED.
 * @param[in] period Period in nanoseconds.
 * @param[in] pulse  Pulse width in nanoseconds.
 *
 * @return Same as @c pwm_set_dt.
 */
int SetPwm(const struct pwm_dt_spec *spec, uint32_t period, uint32_t pulse);
#endif

} /* namespace IOShell */
} /* namespace Nrf */
