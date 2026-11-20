/* USER CODE BEGIN Header */
/**
    ******************************************************************************
    * @file           : drv_gpio.c
    * @brief          : GPIO driver implementation
    ******************************************************************************
    * @attention
    *
    * Copyright (c) 2026 Global Technologies.
    * All rights reserved.
    *
    ******************************************************************************
    */
/* USER CODE END Header */

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* 1. Direct pairing header (Corresponding header for this source file) */
#include "drv_gpio.h"
/* 2. C standard library headers (Alphabetical order) */

/* 3. Project internal / System-related headers */
#include "main.h"
#include "drv_timer.h"
#include "drv_uart.h"
#include "common_def.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define VDD_RAMP_UP_MS              (10)  // Delay in milliseconds for VDD ramp-up
#define VDD_RAMP_DOWN_MS            (50)  // Delay in milliseconds for VDD ramp-down
#define VLED_RAMP_UP_MS             (10)  // Delay in milliseconds for VLED ramp-up
#define VLED_RAMP_DOWN_MS           (10)  // Delay in milliseconds for VLED ramp-down
#define RELAY_STABLE_MS             (10)  // Delay in milliseconds for relay stabilization
#define SPI_CS_SETUP_US             (5U)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void drv_gpio_init(void)
{
    drv_gpio_clear_id601();

    drv_gpio_ic603_cs(false);

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [MCU] GPIO initialized successfully.");
}
void drv_gpio_clear_id601(void)
{
    drv_gpio_id601_vcc(ID601_VCC_OFF);
    drv_gpio_id601_vled(ID601_VLED_OFF);
}

bool drv_gpio_id601_vcc(uint16_t state)
{
    switch (state)
    {
        case ID601_VCC_OFF:
        {
            LL_GPIO_SetOutputPin(ID601_VCC_EN_MBD_GPIO_Port, ID601_VCC_EN_MBD_Pin);
            drv_tim_delay_ms(VDD_RAMP_DOWN_MS);
            break;
        }
        case ID601_VCC_3V3:
        {
            LL_GPIO_ResetOutputPin(ID601_VCC_EN_MBD_GPIO_Port, ID601_VCC_EN_MBD_Pin);
            drv_tim_delay_ms(VDD_RAMP_UP_MS);
            break;
        }
        default:
        {
            LL_GPIO_SetOutputPin(ID601_VCC_EN_MBD_GPIO_Port, ID601_VCC_EN_MBD_Pin);
            drv_tim_delay_ms(VDD_RAMP_DOWN_MS);
            return false;
        }
    }
    return true;
}

bool drv_gpio_id601_vled(uint16_t state)
{
    switch (state)
    {
        case ID601_VLED_OFF:
        {
            LL_GPIO_ResetOutputPin(VLED_DCDC_EN_GPIO_Port, VLED_DCDC_EN_Pin);
            LL_GPIO_ResetOutputPin(VLED_R_EN_GPIO_Port, VLED_R_EN_Pin);

            LL_GPIO_ResetOutputPin(VLED_G_OFF_GPIO_Port, VLED_G_OFF_Pin);
            LL_GPIO_ResetOutputPin(VLED_G_SW_GPIO_Port, VLED_G_SW_Pin);

            LL_GPIO_ResetOutputPin(VLED_B_OFF_GPIO_Port, VLED_B_OFF_Pin);
            LL_GPIO_ResetOutputPin(VLED_B_SW_GPIO_Port, VLED_B_SW_Pin);
            drv_tim_delay_ms(VLED_RAMP_DOWN_MS);
            break;
        }
        case ID601_VLED_ON:
        {
            LL_GPIO_SetOutputPin(VLED_DCDC_EN_GPIO_Port, VLED_DCDC_EN_Pin);
            LL_GPIO_SetOutputPin(VLED_R_EN_GPIO_Port, VLED_R_EN_Pin);

            LL_GPIO_SetOutputPin(VLED_G_OFF_GPIO_Port, VLED_G_OFF_Pin);
            LL_GPIO_SetOutputPin(VLED_G_SW_GPIO_Port, VLED_G_SW_Pin);

            LL_GPIO_SetOutputPin(VLED_B_OFF_GPIO_Port, VLED_B_OFF_Pin);
            LL_GPIO_SetOutputPin(VLED_B_SW_GPIO_Port, VLED_B_SW_Pin);
            drv_tim_delay_ms(VLED_RAMP_UP_MS);
            break;
        }
        default:
        {
            LL_GPIO_ResetOutputPin(VLED_DCDC_EN_GPIO_Port, VLED_DCDC_EN_Pin);
            LL_GPIO_ResetOutputPin(VLED_R_EN_GPIO_Port, VLED_R_EN_Pin);

            LL_GPIO_ResetOutputPin(VLED_G_OFF_GPIO_Port, VLED_G_OFF_Pin);
            LL_GPIO_ResetOutputPin(VLED_G_SW_GPIO_Port, VLED_G_SW_Pin);

            LL_GPIO_ResetOutputPin(VLED_B_OFF_GPIO_Port, VLED_B_OFF_Pin);
            LL_GPIO_ResetOutputPin(VLED_B_SW_GPIO_Port, VLED_B_SW_Pin);
            drv_tim_delay_ms(VLED_RAMP_DOWN_MS);
            return false;
        }
    }
    return true;
}











bool drv_gpio_ic603_cs(bool state)
{
    if (true == state)
    {
        LL_GPIO_SetOutputPin(IC603_CS_GPIO_Port, IC603_CS_Pin);
        drv_tim_delay_us(SPI_CS_SETUP_US); // transition and delay
    }
    else
    {
        drv_tim_delay_us(SPI_CS_SETUP_US); // delay and transition
        LL_GPIO_ResetOutputPin(IC603_CS_GPIO_Port, IC603_CS_Pin);
    }
    return true;
}







bool drv_gpio_serialize_out_enable(bool state)
{
    if (true == state)
    {
        LL_GPIO_ResetOutputPin(BUFFER_OE_GPIO_Port, BUFFER_OE_Pin);
    }
    else
    {
        LL_GPIO_SetOutputPin(BUFFER_OE_GPIO_Port, BUFFER_OE_Pin);
    }
    return true;
}

void drv_gpio_ic603_nINT_LD_irq_handler(void)
{

}

void drv_gpio_ic603_nINT_FAULT_irq_handler(void)
{

}

void drv_gpio_btn_task(void)
{
    static uint32_t prev_pin_state = 1U;
    static uint32_t btn_cnt = 0U;
    static bool long_key_flag = false;
    uint32_t now_pin_state = LL_GPIO_IsInputPinSet(B1_GPIO_Port, B1_Pin);

    if (now_pin_state != prev_pin_state)
    {
        if (1U == now_pin_state)
        {
            if (btn_cnt < 50) //500ms
            {
                if (false == long_key_flag)
                {
                    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [GPIO] B1 Short Key");
                }
            }
            btn_cnt = 0;
            long_key_flag = false;
        }
    }
    else
    {
        if (0U == now_pin_state)
        {
            ++btn_cnt;
            if (btn_cnt > 50)
            {
                if (!(btn_cnt % 50))
                {
                    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [GPIO] B1 Long Key");
                    long_key_flag = true;
                }
            }
        }
    }
    prev_pin_state = now_pin_state;
}
/* USER CODE END 0 */
