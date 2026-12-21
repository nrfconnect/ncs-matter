/*
 * Copyright (c) 2026 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include "board/io_shell.h"

#include <zephyr/devicetree.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_string_conv.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

LOG_MODULE_REGISTER(app_io_shell, CONFIG_CHIP_APP_LOG_LEVEL);

#define BUTTONS_NODE  DT_PATH(buttons)
#define LEDS_NODE     DT_PATH(leds)
#define PWM_LEDS_NODE DT_PATH(pwmleds)

#define MAX_HOLD_TIME_MS (60 * 1000)
#define EVENT_QUEUE_SIZE 8
#define LED_CHANGES      5

#if DT_NODE_EXISTS(BUTTONS_NODE)
#define BUTTON_COUNT DT_CHILD_NUM(BUTTONS_NODE)
#else
#define BUTTON_COUNT 0
#endif

#if DT_NODE_EXISTS(LEDS_NODE)
#define LED_COUNT DT_CHILD_NUM(LEDS_NODE)
#else
#define LED_COUNT 0
#endif

#if defined(CONFIG_PWM)
/* PWM LEDs whose PWM controller is disabled cannot be referenced. */
#define PWM_SPEC_AND_COMMA(node)                                                                   \
	COND_CODE_1(DT_NODE_HAS_STATUS(DT_PWMS_CTLR(node), okay), (PWM_DT_SPEC_GET(node),), ())

static const struct pwm_dt_spec pwm_leds[] = {
#if DT_NODE_EXISTS(PWM_LEDS_NODE)
	DT_FOREACH_CHILD_STATUS_OKAY(PWM_LEDS_NODE, PWM_SPEC_AND_COMMA)
#endif
};

#define PWM_LED_COUNT ARRAY_SIZE(pwm_leds)
#else
#define PWM_LED_COUNT 0
#endif

namespace
{

struct ButtonEvent {
	uint32_t state;
	uint32_t hasChanged;
};

struct LedStats {
	bool on;
	uint8_t changes;
	/* Oldest change first. */
	uint32_t changeMs[LED_CHANGES];
};

struct PwmLedStats {
	LedStats led;
	/* Level in percent. */
	uint8_t level;
};

void EventWorkFn(struct k_work *work);
void ReleaseWorkFn(struct k_work *work);

button_handler_t sAppHandler;
atomic_t sSimButtons;
LedStats sLedStats[MAX(LED_COUNT, 1)];
PwmLedStats sPwmLedStats[MAX(PWM_LED_COUNT, 1)];

K_MUTEX_DEFINE(sStatsMutex);
K_MSGQ_DEFINE(sAppIoEventMsgq, sizeof(ButtonEvent), EVENT_QUEUE_SIZE, 4);

K_WORK_DEFINE(sEventWork, EventWorkFn);
K_WORK_DELAYABLE_DEFINE(sReleaseWork, ReleaseWorkFn);

void LedStatsUpdate(LedStats *stats, bool on)
{
	if (stats->on == on) {
		return;
	}

	stats->on = on;

	for (uint8_t i = 0; i < LED_CHANGES - 1; i++) {
		stats->changeMs[i] = stats->changeMs[i + 1];
	}

	stats->changeMs[LED_CHANGES - 1] = k_uptime_get_32();
	if (stats->changes < LED_CHANGES) {
		stats->changes++;
	}
}

uint32_t LedStatsToggleRate(const LedStats *stats)
{
	if (stats->changes < LED_CHANGES) {
		return 0;
	}

	uint32_t maxIntervalMs = 0;
	for (uint8_t i = 1; i < LED_CHANGES; i++) {
		maxIntervalMs = MAX(maxIntervalMs, stats->changeMs[i] - stats->changeMs[i - 1]);
	}

	uint32_t newestMs = stats->changeMs[LED_CHANGES - 1];

	/* An LED that has not changed for two of its longest intervals is no longer blinking. */
	if (k_uptime_get_32() - newestMs > 2 * maxIntervalMs) {
		return 0;
	}

	return (newestMs - stats->changeMs[0]) / (LED_CHANGES - 1);
}

void EventWorkFn(struct k_work *work)
{
	ButtonEvent evt;

	ARG_UNUSED(work);

	while (k_msgq_get(&sAppIoEventMsgq, &evt, K_NO_WAIT) == 0) {
		sAppHandler(evt.state, evt.hasChanged);
	}
}

int EventQueue(uint32_t state, uint32_t hasChanged)
{
	ButtonEvent evt{ state, hasChanged };

	return k_msgq_put(&sAppIoEventMsgq, &evt, K_NO_WAIT);
}

void ReleaseWorkFn(struct k_work *work)
{
	uint32_t mask = static_cast<uint32_t>(atomic_get(&sSimButtons));

	ARG_UNUSED(work);

	if (mask == 0) {
		return;
	}

	/* Queue the release before clearing the simulated state, so that a new
	 * press cannot be queued ahead of this release.
	 */
	int err = EventQueue(dk_get_buttons(), mask);
	atomic_clear(&sSimButtons);

	if (err) {
		LOG_ERR("Button event queue full, release of 0x%x lost", mask);
		return;
	}

	k_work_submit(&sEventWork);
}

int PressStart(const struct shell *sh, uint32_t id, unsigned long holdMs)
{
	uint32_t mask = BIT(id);

	if (!atomic_cas(&sSimButtons, 0, mask)) {
		shell_error(sh, "Another button press is in progress");
		return -EBUSY;
	}

	int err = EventQueue(Nrf::IOShell::GetButtons(), mask);
	if (err) {
		atomic_clear(&sSimButtons);
		shell_error(sh, "Button event queue full, try again");
		return err;
	}

	k_work_submit(&sEventWork);
	k_work_reschedule(&sReleaseWork, K_MSEC(holdMs));
	return 0;
}

int ParseId(const struct shell *sh, const char *str, size_t count, const char *what, uint32_t *id)
{
	int err = 0;
	unsigned long val = shell_strtoul(str, 0, &err);

	if (count == 0) {
		shell_error(sh, "No %ss available", what);
		return -ENODEV;
	}

	if (err || val >= count) {
		shell_error(sh, "Invalid %s ID, must be <0, %u>", what,
			    static_cast<unsigned int>(count - 1));
		return -EINVAL;
	}

	*id = static_cast<uint32_t>(val);
	return 0;
}

int ButtonPress(const struct shell *sh, const char *idStr, unsigned long holdMs)
{
	uint32_t id;

	if (sAppHandler == nullptr) {
		shell_error(sh, "Not initialized, Nrf::IOShell::Init() was not called");
		return -ENODEV;
	}

	int err = ParseId(sh, idStr, BUTTON_COUNT, "button", &id);
	if (err) {
		return err;
	}

	return PressStart(sh, id, holdMs);
}

int CmdButtonPress(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);

	return ButtonPress(sh, argv[1], 0);
}

int CmdButtonHold(const struct shell *sh, size_t argc, char **argv)
{
	int err = 0;

	ARG_UNUSED(argc);

	long holdMs = shell_strtol(argv[2], 0, &err);
	if (err || !IN_RANGE(holdMs, 0, MAX_HOLD_TIME_MS)) {
		shell_error(sh, "Invalid hold time, must be <0, %u> ms", MAX_HOLD_TIME_MS);
		return -EINVAL;
	}

	return ButtonPress(sh, argv[1], holdMs);
}

int CmdButtonGet(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t id;

	ARG_UNUSED(argc);

	int err = ParseId(sh, argv[1], BUTTON_COUNT, "button", &id);
	if (err) {
		return err;
	}

	shell_print(sh, "Button %u: %u", id, (Nrf::IOShell::GetButtons() & BIT(id)) ? 1 : 0);
	return 0;
}

int CmdLedGet(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t id;

	ARG_UNUSED(argc);

	int err = ParseId(sh, argv[1], LED_COUNT, "LED", &id);
	if (err) {
		return err;
	}

	k_mutex_lock(&sStatsMutex, K_FOREVER);
	bool on = sLedStats[id].on;
	k_mutex_unlock(&sStatsMutex);

	shell_print(sh, "LED %u: %u", id, on ? 1 : 0);
	return 0;
}

int CmdLedToggleRate(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t id;

	ARG_UNUSED(argc);

	int err = ParseId(sh, argv[1], LED_COUNT, "LED", &id);
	if (err) {
		return err;
	}

	k_mutex_lock(&sStatsMutex, K_FOREVER);
	LedStats stats = sLedStats[id];
	k_mutex_unlock(&sStatsMutex);

	shell_print(sh, "LED %u toggle_rate: %u", id, LedStatsToggleRate(&stats));
	return 0;
}

int CmdPwmGet(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t id;

	ARG_UNUSED(argc);

	int err = ParseId(sh, argv[1], PWM_LED_COUNT, "PWM LED", &id);
	if (err) {
		return err;
	}

	k_mutex_lock(&sStatsMutex, K_FOREVER);
	uint8_t level = sPwmLedStats[id].level;
	k_mutex_unlock(&sStatsMutex);

	shell_print(sh, "PWM LED %u: %u", id, level);
	return 0;
}

int CmdPwmToggleRate(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t id;

	ARG_UNUSED(argc);

	int err = ParseId(sh, argv[1], PWM_LED_COUNT, "PWM LED", &id);
	if (err) {
		return err;
	}

	k_mutex_lock(&sStatsMutex, K_FOREVER);
	LedStats stats = sPwmLedStats[id].led;
	k_mutex_unlock(&sStatsMutex);

	shell_print(sh, "PWM LED %u toggle_rate: %u", id, LedStatsToggleRate(&stats));
	return 0;
}

} /* namespace */

namespace Nrf
{
namespace IOShell
{

void Init(button_handler_t handler)
{
	sAppHandler = handler;
}

uint32_t GetButtons()
{
	return dk_get_buttons() | static_cast<uint32_t>(atomic_get(&sSimButtons));
}

int SetLed(uint8_t ledIdx, uint32_t val)
{
	int err = dk_set_led(ledIdx, val);
	if (err || ledIdx >= LED_COUNT) {
		return err;
	}

	k_mutex_lock(&sStatsMutex, K_FOREVER);
	LedStatsUpdate(&sLedStats[ledIdx], val != 0);
	k_mutex_unlock(&sStatsMutex);
	return 0;
}

#if defined(CONFIG_PWM)
int SetPwm(const struct pwm_dt_spec *spec, uint32_t period, uint32_t pulse)
{
	int err = pwm_set_dt(spec, period, pulse);
	if (err) {
		return err;
	}

	for (size_t i = 0; i < PWM_LED_COUNT; i++) {
		if (pwm_leds[i].dev == spec->dev && pwm_leds[i].channel == spec->channel) {
			uint32_t level =
				period ? static_cast<uint32_t>(static_cast<uint64_t>(pulse) * 100U /
							       period)
				       : 0;
			k_mutex_lock(&sStatsMutex, K_FOREVER);
			sPwmLedStats[i].level = static_cast<uint8_t>(MIN(level, 100U));
			LedStatsUpdate(&sPwmLedStats[i].led, pulse > 0);
			k_mutex_unlock(&sStatsMutex);
			break;
		}
	}

	return 0;
}
#endif

} /* namespace IOShell */
} /* namespace Nrf */

SHELL_STATIC_SUBCMD_SET_CREATE(sub_button,
	SHELL_CMD_ARG(press, NULL,
		      "<id>\nShort press of a button",
		      CmdButtonPress, 2, 0),
	SHELL_CMD_ARG(hold, NULL,
		      "<id> <time_ms>\nHold a button for time_ms, then release it",
		      CmdButtonHold, 3, 0),
	SHELL_CMD_ARG(get, NULL,
		      "<id>\nPrint the button state (0 or 1)",
		      CmdButtonGet, 2, 0),
	SHELL_SUBCMD_SET_END);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_led,
	SHELL_CMD_ARG(get, NULL,
		      "<id>\nPrint the LED state (0 or 1)",
		      CmdLedGet, 2, 0),
	SHELL_CMD_ARG(get_toggle_rate, NULL,
		      "<id>\nPrint the average time between the last five LED changes\n"
		      "in ms, or 0 if the LED is not blinking",
		      CmdLedToggleRate, 2, 0),
	SHELL_SUBCMD_SET_END);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_pwm,
	SHELL_CMD_ARG(get, NULL,
		      "<id>\nPrint the PWM LED level (0-100)",
		      CmdPwmGet, 2, 0),
	SHELL_CMD_ARG(get_toggle_rate, NULL,
		      "<id>\nPrint the average time between the last five PWM LED\n"
		      "on/off changes in ms, or 0 if the PWM LED is not blinking",
		      CmdPwmToggleRate, 2, 0),
	SHELL_SUBCMD_SET_END);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_app_io,
	SHELL_CMD(button, &sub_button, "Simulate buttons and read their state", NULL),
	SHELL_CMD(led, &sub_led, "Read LED states", NULL),
	SHELL_COND_CMD(CONFIG_PWM, pwm, &sub_pwm, "Read PWM LED states", NULL),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(app_io, &sub_app_io, "Simulate buttons and read LED states", NULL);
