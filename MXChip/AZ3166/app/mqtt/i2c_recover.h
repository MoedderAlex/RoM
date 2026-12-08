/*
 *  This program and the accompanying materials are made available
 *  under the terms of the MIT license which is available at
 *  https://opensource.org/license/mit.
 *
 *  SPDX-License-Identifier: MIT
 */

#ifndef _I2C_RECOVER_H
#define _I2C_RECOVER_H

/* Re-initializes the shared I2C1 peripheral if the HAL reports it is not ready, and falls back to a GPIO
 * level bus recovery (SCL clocking + manual STOP) if that is not enough. Call it from the thread that owns
 * the I2C bus (telemetry thread: OLED and sensors) between transactions, never while one is in progress. */
void i2c_recover_if_stuck(void);

/* Unconditional GPIO level bus recovery, for a slave that holds SDA low. */
void i2c_bus_recover(void);

#endif // _I2C_RECOVER_H
