/*
 *  This program and the accompanying materials are made available
 *  under the terms of the MIT license which is available at
 *  https://opensource.org/license/mit.
 *
 *  SPDX-License-Identifier: MIT
 */

#include "fault_inject.h"

#include "board_init.h"
#include "cloud_config.h"
#include <stdio.h>

#define BUTTON_POLL_MS 100
#define LED_PWM_MAX    2047
#define LED_PWM_OFF    0

/* Single words: plain loads and stores are atomic on Cortex-M4, no mutex needed. */
static volatile fault_mode_t requested_mode = FAULT_NONE;
static volatile fault_mode_t applied_mode   = FAULT_NONE;

/* app/common/board_init.c defines weak button callbacks that drive the RGB LED with a demo ramp. They would
 * fight the fault LED, so override them: the buttons are polled here instead. */
void button_a_callback(void)
{
}

void button_b_callback(void)
{
}

static void set_fault_led(bool fault_active)
{
    RGB_LED_SET_R(fault_active ? LED_PWM_MAX : LED_PWM_OFF);
    RGB_LED_SET_G(LED_PWM_OFF);
    RGB_LED_SET_B(LED_PWM_OFF);
}

void fault_inject_thread_entry(ULONG parameter)
{
    (void)parameter;
    fault_mode_t last_mode = (fault_mode_t)-1;

    for (;;)
    {
        bool a = BUTTON_A_IS_PRESSED;
        bool b = BUTTON_B_IS_PRESSED;
        fault_mode_t mode = (a && b) ? FAULT_OUT_OF_RANGE : (b ? FAULT_DROPOUT : (a ? FAULT_STUCK : FAULT_NONE));

        requested_mode = mode;
        if (mode != last_mode)
        {
            last_mode = mode;
            set_fault_led(mode != FAULT_NONE);
            printf("Fault mode: %s\r\n", mode == FAULT_NONE ? "NONE" : fault_inject_label(mode));
        }

        tx_thread_sleep((TX_TIMER_TICKS_PER_SECOND * BUTTON_POLL_MS) / 1000);
    }
}

fault_mode_t fault_inject_mode(void)
{
    return requested_mode;
}

const char* fault_inject_label(fault_mode_t mode)
{
    switch (mode)
    {
        case FAULT_STUCK:
            return "STUCK";
        case FAULT_DROPOUT:
            return "DROPOUT";
        case FAULT_OUT_OF_RANGE:
            return "OUT OF RANGE";
        default:
            return NULL;
    }
}

float fault_inject_apply(float real_temp_c)
{
    static fault_mode_t last_mode = FAULT_NONE;
    static float frozen_value     = 0.0f;
    static float ramp_value       = 0.0f;
    const float ramp_step_c       = (FAULT_RAMP_C_PER_S * TELEMETRY_INTERVAL_MS) / 1000.0f;

    fault_mode_t mode = requested_mode;
    float published   = real_temp_c;

    if (mode == FAULT_STUCK)
    {
        if (last_mode != FAULT_STUCK)
        {
            frozen_value = real_temp_c;
        }
        published = frozen_value;
    }
    else if (mode == FAULT_OUT_OF_RANGE)
    {
        if (last_mode != FAULT_OUT_OF_RANGE)
        {
            ramp_value = real_temp_c;
        }
        ramp_value += ramp_step_c;
        if (ramp_value > FAULT_RAMP_MAX_C)
        {
            ramp_value = FAULT_RAMP_MAX_C;
        }
        published = ramp_value;
    }

    last_mode    = mode;
    applied_mode = mode;
    return published;
}

fault_mode_t fault_inject_applied_mode(void)
{
    return applied_mode;
}
