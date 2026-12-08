/*
 *  This program and the accompanying materials are made available
 *  under the terms of the MIT license which is available at
 *  https://opensource.org/license/mit.
 *
 *  SPDX-License-Identifier: MIT
 */

#ifndef _FAULT_INJECT_H
#define _FAULT_INJECT_H

#include "tx_api.h"

#include <stdbool.h>

/* Held buttons: A = STUCK, B = DROPOUT, A+B = OUT_OF_RANGE. The fault ends when the button is released. */
typedef enum
{
    FAULT_NONE         = 0,
    FAULT_STUCK        = 1, /* value and seq frozen, messages keep coming */
    FAULT_DROPOUT      = 2, /* no messages, MQTT stays connected */
    FAULT_OUT_OF_RANGE = 3  /* temperature ramps up to FAULT_RAMP_MAX_C */
} fault_mode_t;

/* Out of range ramp: FAULT_RAMP_C_PER_S per second (so 10 degC per 500 ms message), held at FAULT_RAMP_MAX_C. */
#ifndef FAULT_RAMP_C_PER_S
#define FAULT_RAMP_C_PER_S 20.0f
#endif
#ifndef FAULT_RAMP_MAX_C
#define FAULT_RAMP_MAX_C 160.0f
#endif

/* Button polling thread: sole writer of the requested mode, drives the RGB LED (red while a fault is active). */
void fault_inject_thread_entry(ULONG parameter);

/* Mode requested by the buttons right now. */
fault_mode_t fault_inject_mode(void);

/* Short label for the OLED ("STUCK", "DROPOUT", "OUT OF RANGE"), NULL for FAULT_NONE. */
const char* fault_inject_label(fault_mode_t mode);

/* Telemetry thread only, once per cycle: latches the requested mode and returns the temperature to publish. */
float fault_inject_apply(float real_temp_c);

/* Mode latched by the last fault_inject_apply(); what the message being built must follow. */
fault_mode_t fault_inject_applied_mode(void);

#endif // _FAULT_INJECT_H
