/* USER CODE BEGIN Header */
/**
    ******************************************************************************
    * @file           : test.c
    * @brief          : test implementation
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
#include "id804_test.h"
/* 2. C standard library headers (Alphabetical order) */

/* 3. Project internal / System-related headers */
#include "drv_id804.h"
#include "drv_gpio.h"
#include "drv_uart.h"
#include "drv_spi.h"
#include "drv_timer.h"
#include "cmsis_os2.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef struct tag_ID804_TEST_INFO
{
    uint16_t dev_addr;
    uint16_t target;
    uint64_t data;
} _id804_test_info_t;

typedef enum tag_ID804_STRIP_MODE
{
    ID804_STRIP_LVDS,
    ID804_STRIP_CAN
} id804_strip_mode_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
static osMessageQueueId_t strip_request_queue;
static id804_strip_mode_t gt_id804_strip_mode;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void id804_test_iih_iil(void)
{
    drv_gpio_id804_vcc(ID804_VCC_5V0);
    drv_uart_printf("\r\n    ID804 VDD set to 5V.");

    drv_gpio_id804_vled(ID804_VLED_ON);
    drv_uart_printf("\r\n    ID804 VLED turned ON.");

    drv_gpio_id804_sio1_lvds(ID804_IO_CON);
    drv_uart_printf("\r\n    ID804 SIO1 LVDS set to ENABLE.");

    drv_gpio_id804_sio2_lvds(ID804_IO_CON);
    drv_uart_printf("\r\n    ID804 SIO2 LVDS set to ENABLE.");

    drv_gpio_buffer_output_disable();
    drv_gpio_id804_tm0_to_OPEN();
}

void id804_test_v_temp_sen(void)
{
    id804_boot_i2c();
    drv_gpio_buffer_output_disable();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x808U }
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_v_bgr(void)
{
    id804_boot_i2c();
    drv_gpio_buffer_output_disable();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x818U }
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_1v5_ldo(void)
{
    id804_boot_i2c();
    drv_gpio_buffer_output_disable();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x820U }
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_osc(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0xC00U }
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_adc_gain(void)
{
    id804_boot_i2c();
    drv_gpio_buffer_output_disable();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x810U }
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_adc_temp(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TEMP,         0x000U }
    };

    id804_write(info[0].dev_addr, info[0].target, info[0].data);

    drv_timer_delay_ms(1000U);

    id804_read(info[1].dev_addr, info[1].target, &info[1].data);

    float temp = (30 + ((float)info[1].data - 440) / 4.4f);
    drv_uart_printf("\r\n    [ID804] [Temp] %.3f\r\n", (double)temp);
}

void id804_test_driver_r(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 VLED turned OFF.");

    _id804_test_info_t info[7] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL3,  0xA5AU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP2_MIRROR14, 0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_CURR_MAX_LVL,  0xBA3U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x804U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_1,         0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_2,         0xFFFU }
    };
    for (uint16_t i = 0U; i < 7U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_driver_g(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 VLED turned OFF.");

    _id804_test_info_t info[7] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL3,  0xA5AU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP2_MIRROR15, 0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_CURR_MAX_LVL,  0xBA3U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x802U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_1,         0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_2,         0xFFFU }
    };
    for (uint16_t i = 0U; i < 7U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_driver_b(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 VLED turned OFF.");

    _id804_test_info_t info[7] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL3,  0xA5AU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP2_MIRROR16, 0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_CURR_MAX_LVL,  0xBA3U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL,  0x801U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_1,         0xFFFU },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_RGB_2,         0xFFFU }
    };
    for (uint16_t i = 0U; i < 7U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_deepsleep(void)
{
    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR,   0x000U },
        { 0U, ID804_CMD_GODEEPSLEEP, 0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_write(info[1].dev_addr, info[1].target, info[1].data);
}

void id804_test_sleep(void)
{
    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR, 0x000U },
        { 0U, ID804_CMD_GOSLEEP,   0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_write(info[1].dev_addr, info[1].target, info[1].data);
}

void id804_test_active(void)
{
    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR, 0x000U },
        { 0U, ID804_CMD_GOACTIVE,  0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_write(info[1].dev_addr, info[1].target, info[1].data);
}

void id804_test_por(void)
{
    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");
    drv_uart_printf("\r\n    Repeat \"id804_initbidir 1\" while response is received.");
}

void id804_test_protocol_1p8_mhz(void)
{
    drv_spi_clock_speed_change(BAUDRATE_1P8MHz);
    drv_uart_printf("\r\n    ID804 Change SPI clock speed to 1.8MHz.");

    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR,    0x000U },
        { 1U, ID804_CMD_READ_STATUS1, 0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_read(info[1].dev_addr, info[1].target, &info[1].data);

    drv_uart_printf("\r\n    [ID804] PROTOCOL MCU 1.8MHz Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[1].data >> (40U - i * 8U)) & 0xFFU);
    }
    drv_spi_clock_speed_change(BAUDRATE_2P0MHz);
}

void id804_test_protocol_2p0_mhz(void)
{
    drv_spi_clock_speed_change(BAUDRATE_2P0MHz);
    drv_uart_printf("\r\n    ID804 Change SPI clock speed to 2.0MHz.");

    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR,    0x000U },
        { 1U, ID804_CMD_READ_STATUS1, 0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_read(info[1].dev_addr, info[1].target, &info[1].data);


    drv_uart_printf("\r\n    [ID804] PROTOCOL MCU 2.0MHz Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[1].data >> (40U - i * 8U)) & 0xFFU);
    }
    drv_spi_clock_speed_change(BAUDRATE_2P0MHz);
}

void id804_test_protocol_2p2_mhz(void)
{
    drv_spi_clock_speed_change(BAUDRATE_2P2MHz);
    drv_uart_printf("\r\n    ID804 Change SPI clock speed to 2.2MHz.");

    id804_boot_me();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE MCU\" executed.");

    _id804_test_info_t info[2] =
    {
        { 1U, ID804_CMD_INITBIDIR,    0x000U },
        { 1U, ID804_CMD_READ_STATUS1, 0x000U }
    };
    id804_read(info[0].dev_addr, info[0].target, &info[0].data);
    id804_read(info[1].dev_addr, info[1].target, &info[1].data);

    drv_uart_printf("\r\n    [ID804] PROTOCOL MCU 2.2MHz Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[1].data >> (40U - i * 8U)) & 0xFFU);
    }
    drv_spi_clock_speed_change(BAUDRATE_2P0MHz);
}

void id804_test_protocol_can(void)
{
    id804_boot_can(ID804_COMM_FORWARD);
    drv_uart_printf("\r\n    ID804 boot with \"FORWARD CAN\" executed.");

    _id804_test_info_t info[3] =
    {
        { 1U, ID804_CMD_INITBIDIR,    0x000U },
        { 2U, ID804_CMD_READ_STATUS1, 0x000U },
        { 1U, ID804_CMD_READ_STATUS1, 0x000U }
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_read(info[i].dev_addr, info[i].target, &info[i].data);
    }

    drv_uart_printf("\r\n    [ID804] PROTOCOL CAN ID804 2nd Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[1].data >> (40U - i * 8U)) & 0xFFU);
    }

    drv_uart_printf("\r\n    [ID804] PROTOCOL CAN ID804 1st Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[2].data >> (40U - i * 8U)) & 0xFFU);
    }
}

void id804_test_protocol_lvds(void)
{
    id804_boot_lvds(ID804_COMM_FORWARD);
    drv_uart_printf("\r\n    ID804 boot with \"FORWARD LVDS\" executed.");

    _id804_test_info_t info[3] =
    {
        { 1U, ID804_CMD_INITBIDIR,    0x000U },
        { 2U, ID804_CMD_READ_STATUS1, 0x000U },
        { 1U, ID804_CMD_READ_STATUS1, 0x000U }
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_read(info[i].dev_addr, info[i].target, &info[i].data);
    }

    drv_uart_printf("\r\n    [ID804] PROTOCOL LVDS ID804 2nd Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[1].data >> (40U - i * 8U)) & 0xFFU);
    }

    drv_uart_printf("\r\n    [ID804] PROTOCOL LVDS ID804 1st Result: ");
    for (uint16_t i = 0U; i < 6U; ++i)
    {
        drv_uart_printf("%02X ", (uint8_t)(info[2].data >> (40U - i * 8U)) & 0xFFU);
    }
}

void id804_test_vdd_osc(void)
{
    id804_boot_i2c();
    drv_gpio_buffer_output_disable();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x830U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_uvlo(void)
{
    id804_boot_i2c();
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x001U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_r_open(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x002U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_g_open(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x003U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_b_open(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x004U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_r_short(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x005U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_g_short(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x006U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_b_short(void)
{
    id804_boot_i2c();
    drv_gpio_id804_vled(ID804_VLED_OFF);
    drv_uart_printf("\r\n    ID804 boot with \"SINGLE I2C\" executed.");

    _id804_test_info_t info[2] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_OTP_CONTROL1, 0x007U },
    };
    for (uint16_t i = 0U; i < 2U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }
}

void id804_test_sio1_se(void)
{
    id804_boot_test_sio1_se();

    _id804_test_info_t info[3] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x880U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x8b8U },
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }

    drv_gpio_id804_sio1_i2c(ID804_IO_DIS);
    drv_gpio_id804_tm1_to_VDD();
}

void id804_test_sio2_se(void)
{
    id804_boot_test_sio2_se();

    _id804_test_info_t info[3] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x980U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x9b8U },
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }

    drv_gpio_id804_sio1_i2c(ID804_IO_DIS);
    drv_gpio_id804_tm1_to_VDD();
}

void id804_test_sio1_lvds(void)
{
    id804_boot_test_sio1_lvds();

    _id804_test_info_t info[3] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x840U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x878U },
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }

    drv_gpio_id804_sio1_i2c(ID804_IO_DIS);
    drv_gpio_id804_tm1_to_VDD();
}

void id804_test_sio2_lvds(void)
{
    id804_boot_test_sio2_lvds();

    _id804_test_info_t info[3] =
    {
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x800U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x940U },
        { ID804_DEV_ADDR_DUMMY, ID804_ADDR_TRIM_CONTROL, 0x978U },
    };
    for (uint16_t i = 0U; i < 3U; ++i)
    {
        id804_write(info[i].dev_addr, info[i].target, info[i].data);
    }

    drv_gpio_id804_sio1_i2c(ID804_IO_DIS);
    drv_gpio_id804_tm1_to_VDD();
}

void id804_strip_init_type_LVDS(void)
{
    id804_boot_lvds(ID804_COMM_FORWARD);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_RESET, 0U);
    osDelay(1000U);

    uint64_t dummy = 0U;
    id804_read(1U, ID804_CMD_INITBIDIR, &dummy);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_GOACTIVE, 0U);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_SET_CURR_MAX_LVL, 0xBA3U);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_SET_RGB, 0xFFFFFFU);
    osDelay(1000U);
}

void id804_strip_init_type_CAN(void)
{
    id804_boot_can(ID804_COMM_FORWARD);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_RESET, 0U);
    osDelay(1000U);

    uint64_t dummy = 0U;
    id804_read(1U, ID804_CMD_INITBIDIR, &dummy);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_GOACTIVE, 0U);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_SET_CURR_MAX_LVL, 0xBA3U);
    osDelay(1000U);

    id804_write(0U, ID804_CMD_SET_RGB, 0xFFFFFFU);
    osDelay(1000U);
}

bool id804_strip_queue_init(void)
{
    gt_id804_strip_mode = ID804_STRIP_CAN;
    strip_request_queue = osMessageQueueNew(4U, sizeof(id804_strip_mode_t), NULL);
    return strip_request_queue != NULL;
}

bool id804_strip_request(void)
{
    if (osOK != osMessageQueuePut(strip_request_queue, &gt_id804_strip_mode, 0U, 0U))
    {
        drv_uart_printf("\r\n    [RTOS] Queue Error Occurred!");
        return false;
    }
    return true;
}

bool id804_strip_change(void)
{
    if (ID804_STRIP_LVDS == gt_id804_strip_mode)
    {
        gt_id804_strip_mode = ID804_STRIP_CAN;
        drv_uart_printf("\r\n    [ID804] initialized to CAN strip type");
    }
    else if (ID804_STRIP_CAN == gt_id804_strip_mode)
    {
        gt_id804_strip_mode = ID804_STRIP_LVDS;
        drv_uart_printf("\r\n    [ID804] initialized to LVDS strip type");
    }
    else
    {
        gt_id804_strip_mode = ID804_STRIP_LVDS;
        drv_uart_printf("\r\n    [ID804] initialized to LVDS strip type");
    }
    return true;
}

void id804_strip_init_task(void)
{
    id804_strip_mode_t mode;

    if (osOK != osMessageQueueGet(strip_request_queue, &mode, NULL, osWaitForever))
    {
        return;
    }

    switch (mode)
    {
        case ID804_STRIP_LVDS:
        {
            id804_strip_init_type_LVDS();
            break;
        }

        case ID804_STRIP_CAN:
        {
            id804_strip_init_type_CAN();
            break;
        }
    }
}
/* USER CODE END 0 */
