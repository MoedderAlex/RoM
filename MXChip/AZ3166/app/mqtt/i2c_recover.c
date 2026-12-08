/*
 *  This program and the accompanying materials are made available
 *  under the terms of the MIT license which is available at
 *  https://opensource.org/license/mit.
 *
 *  SPDX-License-Identifier: MIT
 */

#include "i2c_recover.h"

#include "board_init.h"
#include "stm32f4xx_hal.h"

/* Defined in app/common/board_init.c (I2C1_Init). */
extern I2C_HandleTypeDef I2cHandle;

/* I2C1 SCL = PB8, SDA = PB9 (AF4, open drain, pull-up): must match HAL_I2C_MspInit(). */
#define I2C_SCL_PIN GPIO_PIN_8
#define I2C_SDA_PIN GPIO_PIN_9

/* Crude busy wait of a few microseconds. HAL_Delay() is not usable: SysTick is reconfigured for ThreadX. */
static void busy_wait_short(void)
{
    for (volatile int i = 0; i < 400; i++)
    {
    }
}

/* A slave that stops mid-byte can hold SDA low; re-initializing the master does not release it. Take SCL/SDA
 * over as GPIO, clock SCL up to 9 times until the slave lets go of SDA, send a STOP, then hand the pins back
 * to the peripheral. */
void i2c_bus_recover(void)
{
    GPIO_InitTypeDef gpio = {0};
    int i;

    gpio.Mode  = GPIO_MODE_OUTPUT_OD;
    gpio.Pull  = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_HIGH;

    gpio.Pin = I2C_SCL_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin = I2C_SDA_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);

    HAL_GPIO_WritePin(GPIOB, I2C_SCL_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(GPIOB, I2C_SDA_PIN, GPIO_PIN_SET);
    busy_wait_short();

    for (i = 0; i < 9; i++)
    {
        if (HAL_GPIO_ReadPin(GPIOB, I2C_SDA_PIN) == GPIO_PIN_SET)
        {
            break;
        }
        HAL_GPIO_WritePin(GPIOB, I2C_SCL_PIN, GPIO_PIN_RESET);
        busy_wait_short();
        HAL_GPIO_WritePin(GPIOB, I2C_SCL_PIN, GPIO_PIN_SET);
        busy_wait_short();
    }

    /* STOP condition: SDA low to high while SCL is high. */
    HAL_GPIO_WritePin(GPIOB, I2C_SDA_PIN, GPIO_PIN_RESET);
    busy_wait_short();
    HAL_GPIO_WritePin(GPIOB, I2C_SCL_PIN, GPIO_PIN_SET);
    busy_wait_short();
    HAL_GPIO_WritePin(GPIOB, I2C_SDA_PIN, GPIO_PIN_SET);
    busy_wait_short();

    gpio.Mode      = GPIO_MODE_AF_OD;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_HIGH;
    gpio.Alternate = GPIO_AF4_I2C1;
    gpio.Pin       = I2C_SCL_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);
    gpio.Pin       = I2C_SDA_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);

    HAL_I2C_DeInit(&I2cHandle);
    HAL_I2C_Init(&I2cHandle);
}

void i2c_recover_if_stuck(void)
{
    if (HAL_I2C_GetState(&I2cHandle) != HAL_I2C_STATE_READY)
    {
        HAL_I2C_DeInit(&I2cHandle);
        HAL_I2C_Init(&I2cHandle);

        if (HAL_I2C_GetState(&I2cHandle) != HAL_I2C_STATE_READY)
        {
            i2c_bus_recover();
        }
    }
}
