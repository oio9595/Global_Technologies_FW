/* USER CODE BEGIN Header */
/**
    ******************************************************************************
    * @file           : id601_trim.c
    * @brief          : id601_trim implementation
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
#include "id601_trim.h"
/* 2. C standard library headers (Alphabetical order) */
#include <stdio.h>
#include <string.h>
#include <math.h>

/* 3. Project internal / System-related headers */
#include "main.h"
#include "drv_uart.h"
#include "drv_gpio.h"
#include "drv_id601.h"
#include "drv_timer.h"
#include "drv_adc.h"
#include "drv_ads114s08.h"
#include "cmsis_os.h"
#include "common_def.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef bool (*trim_setup_func_t)(void);
typedef uint16_t (*trim_apply_code_func_t)(uint16_t, uint16_t);

typedef enum tag_TRIM_STEP_T
{
    TRIM_STEP_NONE = 0U,
    TRIM_STEP_INITIAL,
    TRIM_STEP_SETUP_BY_LIST,
    TRIM_STEP_VSYNC_STOP,
    TRIM_STEP_START_MEASURE,
    TRIM_STEP_GET_MEASURED_VALUE,
    TRIM_STEP_JUDGE_RANGE_UPDATE_REGISTER,
    TRIM_STEP_PREPARE_EFUSE,
    TRIM_STEP_START_EFUSE,
    TRIM_STEP_END_EFUSE,
    TRIM_STEP_PWR_REBOOT,
    TRIM_STEP_VERIFY_OTP_DUMP,
    TRIM_STEP_LOG_SUMMARY,
    TRIM_STEP_PWR_OFF,
    TRIM_STEP_MAX,
} trim_step_t;

typedef struct
{
    bool initialized;
    bool searched;
    uint16_t attempts;
    int32_t low;
    int32_t high;
    uint16_t best_code;
    uint16_t best_reg;
    float best_error;
} trim_search_t;

typedef struct tag_TRIM_INFO
{
    float tmp_value[12][2];
    float value[12];
    uint16_t trim_code[12];
    uint16_t reg_val[12];
    uint16_t ch;
    bool repeat[12];
    trim_search_t search[12];
} trim_info_t;

typedef enum tag_TRIM_RANGE_T
{
    TRIM_RANGE_TARGET = 0U,
    TRIM_RANGE_LOWER,
    TRIM_RANGE_UPPER,
    TRIM_RANGE_MAX,
} trim_range_t;

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define REPEAT_FIRST                (false)
#define REPEAT_SECOND               (true)

//#define RTOS_TIME_DEBUG
#define T_DEFAULT_MS                (1U)
#define T_STABLE_MS                 (10U)
#define T_MEASURE_DONE_MCU_ADC_MS   (1U)
#define T_MEASURE_DONE_MCU_TIM_MS   (60U)
#define T_MEASURE_DONE_ADS_ADC_MS   (10U)
#define T_RAMP_UP_MS                (10U)
#define T_FUSING_DONE_MS            (10U)
#define T_RAMP_DOWN_MS              (10U)

#define ID601_TRIM_GAIN_VREF1               (0x012CU)
#define ID601_TRIM_GAIN_VREF2               (0x0514U)
#define ID601_TRIM_GAIN_MAX_CURR_LVL        (ID601_MAX_CURRENT_LEVEL_08mA)

#define ID601_TRIM_OFFSET_VREF1             (0x00C8U)
#define ID601_TRIM_OFFSET_VREF2             (0x012CU)
#define ID601_TRIM_OFFSET_MAX_CURR_LVL      (ID601_MAX_CURRENT_LEVEL_08mA)

#define TRIM_IREF1_TARGET_UA        (10.0f)   // 10uA
#define TRIM_IREF2_TARGET_UA        (10.0f)   // 10uA
#define TRIM_LDO_DET_TARGET_V       (1.5f)    // 1.5V
#define TRIM_LDO_DIG_TARGET_V       (1.5f)    // 1.5V
#define TRIM_LDO_DAC_TARGET_V       (1.5f)    // 1.5V
#define TRIM_LDO_FLL_TARGET_V       (1.5f)    // 1.5V
#define TRIM_OFS_TEMP_TARGET_V      (0.2094f) // 209.4mV
#define TRIM_OSC_RCTL_TARGET_MHZ    (51.0f)   // 51MHz
#if (ID601_TRIM_GAIN_MAX_CURR_LVL == ID601_MAX_CURRENT_LEVEL_08mA)
    #define TRIM_GAIN_TARGET_MA     ((8.0f * (ID601_TRIM_GAIN_VREF2 - ID601_TRIM_GAIN_VREF1)) / 4095.0f)
#else
    #error "Unsupported ID601_TRIM_GAIN_MAX_CURR_LVL value"
#endif
#if (ID601_TRIM_OFFSET_MAX_CURR_LVL == ID601_MAX_CURRENT_LEVEL_08mA)
    #define TRIM_OFFSET_TARGET_MA   ((8.0f * (ID601_TRIM_OFFSET_VREF2 + ID601_TRIM_OFFSET_VREF1) / 2.0f) / 4095.0f)
#else
    #error "Unsupported ID601_TRIM_OFFSET_MAX_CURR_LVL value"
#endif

#define TRIM_IREF1_TOL_RATIO        (3.0f / 100.0f)
#define TRIM_IREF2_TOL_RATIO        (3.0f / 100.0f)
#define TRIM_LDO_DET_TOL_RATIO      (3.0f / 100.0f)
#define TRIM_LDO_DIG_TOL_RATIO      (3.0f / 100.0f)
#define TRIM_LDO_DAC_TOL_RATIO      (3.0f / 100.0f)
#define TRIM_LDO_FLL_TOL_RATIO      (3.0f / 100.0f)
#define TRIM_OFS_TEMP_TOL_RATIO     (3.0f / 100.0f)
#define TRIM_OSC_RCTL_TOL_RATIO     (3.0f / 100.0f)
#define TRIM_GAIN_TOL_RATIO         (3.0f / 100.0f)
#define TRIM_OFFSET_TOL_RATIO       (3.0f / 100.0f)

#define ID601_TRIM_REG_IREF1_MAX            (0x001FU)
#define ID601_TRIM_REG_IREF2_MAX            (0x001FU)
#define ID601_TRIM_REG_LDO_BGR2_CTL_MAX     (0x001FU)
#define ID601_TRIM_REG_LDO_CTL_MAX          (0x000FU)
#define ID601_TRIM_REG_LDO_DAC_CTL_MAX      (0x001FU)
#define ID601_TRIM_REG_LDO_OSC_CTL_MAX      (0x000FU)
#define ID601_TRIM_REG_OFS_TEMP_MAX         (0x000FU)
#define ID601_TRIM_REG_OSC_RCTL_MAX         (0x001FU)
#define ID601_TRIM_REG_GAIN_MAX             (0x007FU)
#define ID601_TRIM_REG_OFFSET_MAX           (0x01FFU)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */
static bool trim_step_none(thread_data_t *td);
static bool trim_step_initial(thread_data_t *td);
static bool trim_step_setup_by_list(thread_data_t *td);
static bool trim_step_vsync_stop(thread_data_t *td);
static bool trim_step_start_measure(thread_data_t *td);
static bool trim_step_get_measured_value(thread_data_t *td);
static bool trim_step_judge_range_update_register(thread_data_t *td);
static bool trim_step_prepare_efuse(thread_data_t *td);
static bool trim_step_start_efuse(thread_data_t *td);
static bool trim_step_end_efuse(thread_data_t *td);
static bool trim_step_pwr_reboot(thread_data_t *td);
static bool trim_step_verify_otp_dump(thread_data_t *td);
static bool trim_step_log_summary(thread_data_t *td);
static bool trim_step_pwr_off(thread_data_t *td);
/* USER CODE END PFP */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
static const trim_step_handler_t gp_trim_step_handlers[TRIM_STEP_MAX] =
{
    [TRIM_STEP_NONE]                        = trim_step_none,
    [TRIM_STEP_INITIAL]                     = trim_step_initial,
    [TRIM_STEP_SETUP_BY_LIST]               = trim_step_setup_by_list,
    [TRIM_STEP_VSYNC_STOP]                  = trim_step_vsync_stop,
    [TRIM_STEP_START_MEASURE]               = trim_step_start_measure,
    [TRIM_STEP_GET_MEASURED_VALUE]          = trim_step_get_measured_value,
    [TRIM_STEP_JUDGE_RANGE_UPDATE_REGISTER] = trim_step_judge_range_update_register,
    [TRIM_STEP_PREPARE_EFUSE]               = trim_step_prepare_efuse,
    [TRIM_STEP_START_EFUSE]                 = trim_step_start_efuse,
    [TRIM_STEP_END_EFUSE]                   = trim_step_end_efuse,
    [TRIM_STEP_PWR_REBOOT]                  = trim_step_pwr_reboot,
    [TRIM_STEP_VERIFY_OTP_DUMP]             = trim_step_verify_otp_dump,
    [TRIM_STEP_LOG_SUMMARY]                 = trim_step_log_summary,
    [TRIM_STEP_PWR_OFF]                     = trim_step_pwr_off,
};

static const trim_setup_func_t gp_trim_setup_by_list[TRIM_LIST_MAX] =
{
    [TRIM_LIST_IREF1] = id601_trim_setup_iref1,
    [TRIM_LIST_IREF2] = id601_trim_setup_iref2,
    [TRIM_LIST_LDO_DET] = id601_trim_setup_ldo_det,
    [TRIM_LIST_LDO_DIG] = id601_trim_setup_ldo_dig,
    [TRIM_LIST_LDO_DAC] = id601_trim_setup_ldo_dac,
    [TRIM_LIST_LDO_FLL] = id601_trim_setup_ldo_fll,
    [TRIM_LIST_OFS_TEMP] = id601_trim_setup_ofs_temp,
    [TRIM_LIST_OSC_RCTL] = id601_trim_setup_osc_rctl,
    [TRIM_LIST_GAIN] = id601_trim_setup_gain,
    [TRIM_LIST_OFFSET] = id601_trim_setup_offset,
};

static const trim_apply_code_func_t gp_trim_apply_code_by_list[TRIM_LIST_MAX] =
{
    [TRIM_LIST_IREF1] = id601_trim_apply_iref1,
    [TRIM_LIST_IREF2] = id601_trim_apply_iref2,
    [TRIM_LIST_LDO_DET] = id601_trim_apply_ldo_det,
    [TRIM_LIST_LDO_DIG] = id601_trim_apply_ldo_dig,
    [TRIM_LIST_LDO_DAC] = id601_trim_apply_ldo_dac,
    [TRIM_LIST_LDO_FLL] = id601_trim_apply_ldo_fll,
    [TRIM_LIST_OFS_TEMP] = id601_trim_apply_ofs_temp,
    [TRIM_LIST_OSC_RCTL] = id601_trim_apply_osc_rctl,
    [TRIM_LIST_GAIN] = id601_trim_apply_gain,
    [TRIM_LIST_OFFSET] = id601_trim_apply_offset,
};

static const float gf_trim_tolerance[TRIM_LIST_MAX][TRIM_RANGE_MAX] =
{
    [TRIM_LIST_IREF1]    = {     TRIM_IREF1_TARGET_UA,     TRIM_IREF1_TARGET_UA * (1 - TRIM_IREF1_TOL_RATIO),        TRIM_IREF1_TARGET_UA    * (1 + TRIM_IREF1_TOL_RATIO) },
    [TRIM_LIST_IREF2]    = {     TRIM_IREF2_TARGET_UA,     TRIM_IREF2_TARGET_UA * (1 - TRIM_IREF2_TOL_RATIO),        TRIM_IREF2_TARGET_UA    * (1 + TRIM_IREF2_TOL_RATIO) },
    [TRIM_LIST_LDO_DET]  = {    TRIM_LDO_DET_TARGET_V,    TRIM_LDO_DET_TARGET_V * (1 - TRIM_LDO_DET_TOL_RATIO),     TRIM_LDO_DET_TARGET_V  * (1 + TRIM_LDO_DET_TOL_RATIO) },
    [TRIM_LIST_LDO_DIG]  = {    TRIM_LDO_DIG_TARGET_V,    TRIM_LDO_DIG_TARGET_V * (1 - TRIM_LDO_DIG_TOL_RATIO),     TRIM_LDO_DIG_TARGET_V  * (1 + TRIM_LDO_DIG_TOL_RATIO) },
    [TRIM_LIST_LDO_DAC]  = {    TRIM_LDO_DAC_TARGET_V,    TRIM_LDO_DAC_TARGET_V * (1 - TRIM_LDO_DAC_TOL_RATIO),     TRIM_LDO_DAC_TARGET_V  * (1 + TRIM_LDO_DAC_TOL_RATIO) },
    [TRIM_LIST_LDO_FLL]  = {    TRIM_LDO_FLL_TARGET_V,    TRIM_LDO_FLL_TARGET_V * (1 - TRIM_LDO_FLL_TOL_RATIO),     TRIM_LDO_FLL_TARGET_V  * (1 + TRIM_LDO_FLL_TOL_RATIO) },
    [TRIM_LIST_OFS_TEMP] = {   TRIM_OFS_TEMP_TARGET_V,   TRIM_OFS_TEMP_TARGET_V * (1 - TRIM_OFS_TEMP_TOL_RATIO),   TRIM_OFS_TEMP_TARGET_V * (1 + TRIM_OFS_TEMP_TOL_RATIO) },
    [TRIM_LIST_OSC_RCTL] = { TRIM_OSC_RCTL_TARGET_MHZ, TRIM_OSC_RCTL_TARGET_MHZ * (1 - TRIM_OSC_RCTL_TOL_RATIO), TRIM_OSC_RCTL_TARGET_MHZ * (1 + TRIM_OSC_RCTL_TOL_RATIO) },
    [TRIM_LIST_GAIN]     = {      TRIM_GAIN_TARGET_MA,      TRIM_GAIN_TARGET_MA * (1 - TRIM_GAIN_TOL_RATIO),          TRIM_GAIN_TARGET_MA     * (1 + TRIM_GAIN_TOL_RATIO) },
    [TRIM_LIST_OFFSET]   = {    TRIM_OFFSET_TARGET_MA,    TRIM_OFFSET_TARGET_MA * (1 - TRIM_OFFSET_TOL_RATIO),      TRIM_OFFSET_TARGET_MA   * (1 + TRIM_OFFSET_TOL_RATIO) },
};

static const uint16_t gn_trim_code_max[TRIM_LIST_MAX] =
{
    [TRIM_LIST_IREF1]    = ID601_TRIM_CODE_IREF1_MAX,
    [TRIM_LIST_IREF2]    = ID601_TRIM_CODE_IREF2_MAX,
    [TRIM_LIST_LDO_DET]  = ID601_TRIM_CODE_LDO_BGR2_CTL_MAX,
    [TRIM_LIST_LDO_DIG]  = ID601_TRIM_CODE_LDO_CTL_MAX,
    [TRIM_LIST_LDO_DAC]  = ID601_TRIM_CODE_LDO_DAC_CTL_MAX,
    [TRIM_LIST_LDO_FLL]  = ID601_TRIM_CODE_LDO_OSC_CTL_MAX,
    [TRIM_LIST_OFS_TEMP] = ID601_TRIM_CODE_OFS_TEMP_MAX,
    [TRIM_LIST_OSC_RCTL] = ID601_TRIM_CODE_OSC_RCTL_MAX,
    [TRIM_LIST_GAIN]     = ID601_TRIM_CODE_GAIN_MAX,
    [TRIM_LIST_OFFSET]   = ID601_TRIM_CODE_OFFSET_MAX,
};

static const char * const gp_trim_list_name[TRIM_LIST_MAX] =
{
    [TRIM_LIST_NONE]     = "NONE    ",
    [TRIM_LIST_IREF1]    = "IREF1   ",
    [TRIM_LIST_IREF2]    = "IREF2   ",
    [TRIM_LIST_LDO_DET]  = "LDO_DET ",
    [TRIM_LIST_LDO_DIG]  = "LDO_DIG ",
    [TRIM_LIST_LDO_DAC]  = "LDO_DAC ",
    [TRIM_LIST_LDO_FLL]  = "LDO_FLL ",
    [TRIM_LIST_OFS_TEMP] = "OFS_TEMP",
    [TRIM_LIST_OSC_RCTL] = "OSC_RCTL",
    [TRIM_LIST_GAIN]     = "GAIN    ",
    [TRIM_LIST_OFFSET]   = "OFFSET  ",
};

static uint16_t gn_id601_trim_search_mirror_regs[ID601_ADDR_MIRROR_MAX_COUNT] =
{
    [ID601_ADDR_MIRROR1] = 0x000,
    [ID601_ADDR_MIRROR2] = 0x210,
    [ID601_ADDR_MIRROR3] = 0x210,
    [ID601_ADDR_MIRROR4] = 0x810,
    [ID601_ADDR_MIRROR5] = 0x810,
    [ID601_ADDR_MIRROR6] = 0x080,
    [ID601_ADDR_MIRROR_OFS_CH01] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH02] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH03] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH04] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH05] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH06] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH07] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH08] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH09] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH10] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH11] = 0x000,
    [ID601_ADDR_MIRROR_OFS_CH12] = 0x000,
    [ID601_ADDR_MIRROR_GAIN_CH01] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH02] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH03] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH04] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH05] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH06] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH07] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH08] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH09] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH10] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH11] = 0x040,
    [ID601_ADDR_MIRROR_GAIN_CH12] = 0x040,
    [ID601_ADDR_MIRROR_VERSION] = 0x000,
};

static trim_list_t gt_trim_list;
static trim_info_t gt_trim_info[TRIM_LIST_MAX];
static uint8_t gn_id601_trim_iout_gain;
static bool gb_id601_efuse_burn;
/* USER CODE END PV */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void id601_set_efuse_burn_enable(bool enable)
{
    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] %s: EFUSE burn %s", __func__, enable ? "enabled" : "disabled");
    gb_id601_efuse_burn = enable;
}

bool id601_get_efuse_burn_enable(void)
{
    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] %s: EFUSE burn %s", __func__, gb_id601_efuse_burn ? "enabled" : "disabled");
    return gb_id601_efuse_burn;
}

uint16_t id601_get_trim_search_mirror_reg(uint16_t addr)
{
    if (addr >= ID601_ADDR_MIRROR_MAX_COUNT)
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [TRIM] %s: Invalid address 0x%04X", __func__, addr);
        return 0xFFFFU;
    }
    return gn_id601_trim_search_mirror_regs[addr];
}

bool id601_trim_setup_iref1(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_IREF_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    drv_gpio_id601_test_relay(ID601_RELAY_CON);
    return true;
}
bool id601_trim_setup_iref2(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_IREF2_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    drv_gpio_id601_test_relay(ID601_RELAY_CON);
    return true;
}
bool id601_trim_setup_ldo_det(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VREF1P5_BGR2_RES))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    drv_gpio_id601_test_relay(ID601_RELAY_DIS);
    return true;
}
bool id601_trim_setup_ldo_dig(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VDD1P5_DIG_RES))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_ldo_dac(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VDD1P5_DAC_RES))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_ldo_fll(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VDD1P5_FLL_RES))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_ofs_temp(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    // id601_write_test_ana_en(1U, ID601_TEST_ANA_TEST_VREF2_ZTC_O1);

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_ofs_temp_o1(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_TEST_VREF2_ZTC_O1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_ofs_temp_o2(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_TEST_VREF2_ZTC_O2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_osc_rctl(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_IREF_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 1U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    const uint16_t osc_man_en = 1U;
    const uint16_t osc_fll_err_range = 0U;
    const uint16_t osc_fll_man = 8U;
    if (false == id601_write_osc_fll_man2(1U, osc_man_en, osc_fll_err_range, osc_fll_man))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OSC_FLL_MAN2.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_gain(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_IREF_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    const uint16_t gain_max_current_level3 = ID601_TRIM_GAIN_MAX_CURR_LVL;
    const uint16_t gain_max_current_level2 = ID601_TRIM_GAIN_MAX_CURR_LVL;
    const uint16_t gain_max_current_level1 = ID601_TRIM_GAIN_MAX_CURR_LVL;
    if (false == id601_write_max_current_level(1U, gain_max_current_level3, gain_max_current_level2, gain_max_current_level1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURRENT_LEVEL.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_gain_vref1(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_max_curr_vref1(1U, ID601_TRIM_GAIN_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF1.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref2(1U, ID601_TRIM_GAIN_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF2.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref3(1U, ID601_TRIM_GAIN_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF3.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_gain_vref2(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_max_curr_vref1(1U, ID601_TRIM_GAIN_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF1.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref2(1U, ID601_TRIM_GAIN_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF2.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref3(1U, ID601_TRIM_GAIN_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF3.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_offset(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_IREF_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }

    const uint16_t offset_max_current_level3 = ID601_TRIM_OFFSET_MAX_CURR_LVL;
    const uint16_t offset_max_current_level2 = ID601_TRIM_OFFSET_MAX_CURR_LVL;
    const uint16_t offset_max_current_level1 = ID601_TRIM_OFFSET_MAX_CURR_LVL;
    if (false == id601_write_max_current_level(1U, offset_max_current_level3, offset_max_current_level2, offset_max_current_level1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURRENT_LEVEL.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_offset_vref1(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_max_curr_vref1(1U, ID601_TRIM_OFFSET_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF1.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref2(1U, ID601_TRIM_OFFSET_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF2.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref3(1U, ID601_TRIM_OFFSET_VREF1))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF3.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_offset_vref2(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_max_curr_vref1(1U, ID601_TRIM_OFFSET_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF1.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref2(1U, ID601_TRIM_OFFSET_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF2.", __func__);
        return false;
    }
    if (false == id601_write_max_curr_vref3(1U, ID601_TRIM_OFFSET_VREF2))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write MAX_CURR_VREF3.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_bgr1(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VREF_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}
bool id601_trim_setup_bgr2(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    if (false == id601_write_test_ana_en(1U, ID601_TEST_ANA_VREF2_TEST))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write TEST_ANA_EN.", __func__);
        return false;
    }

    const uint16_t _r3F_TEST_EN = 1U;
    const uint16_t _r3F_SW_SEL = 1U;
    const uint16_t _r3F_PWMOUT_FULL = 1U;
    const uint16_t _r3F_MCLK64_O = 0U;
    const uint16_t _r3F_DTEST_MUX_EN = 0U;
    const uint16_t _r3F_RD_EN = 1U;
    const uint16_t _r3F_EXT_CLKIN = 0U;
    const uint16_t _r3F_ADDR_EXT = 0U;
    if (false == id601_write_op_mode(1U, _r3F_TEST_EN, _r3F_SW_SEL, _r3F_PWMOUT_FULL, _r3F_MCLK64_O, _r3F_DTEST_MUX_EN, _r3F_RD_EN, _r3F_EXT_CLKIN, _r3F_ADDR_EXT))
    {
        drv_uart_printf(LOG_LV_WARN, "\r\n    [ID601] %s: Failed to Write OP_MODE.", __func__);
        return false;
    }
    return true;
}

uint16_t id601_trim_apply_iref1(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_IREF1_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_IREF1_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r01 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR2, drv_id601_get_crc_func(), &_r01))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }

    _r01 = id601_set_field(_r01, ID601_OTP2_IREF_CTL_Msk, ID601_OTP2_IREF_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR2, _r01, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_iref2(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_IREF2_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_IREF2_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r02 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR3, drv_id601_get_crc_func(), &_r02))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }

    _r02 = id601_set_field(_r02, ID601_OTP3_IREF2_CTL_Msk, ID601_OTP3_IREF2_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR3, _r02, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_ldo_det(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_LDO_BGR2_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_LDO_BGR2_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r03 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR4, drv_id601_get_crc_func(), &_r03))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r03 = id601_set_field(_r03, ID601_OTP4_LDO_BGR2_CTL_Msk, ID601_OTP4_LDO_BGR2_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR4, _r03, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_ldo_dig(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_LDO_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = (trim_code ^ 0x08U); // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_LDO_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r05 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR6, drv_id601_get_crc_func(), &_r05))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r05 = id601_set_field(_r05, ID601_OTP6_LDO_CTL_Msk, ID601_OTP6_LDO_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR6, _r05, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_ldo_dac(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_LDO_DAC_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_LDO_DAC_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r04 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR5, drv_id601_get_crc_func(), &_r04))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }

    _r04 = id601_set_field(_r04, ID601_OTP5_LDO_DAC_CTL_Msk, ID601_OTP5_LDO_DAC_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR5, _r04, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_ldo_fll(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_LDO_OSC_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_LDO_OSC_CTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r05 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR6, drv_id601_get_crc_func(), &_r05))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r05 = id601_set_field(_r05, ID601_OTP6_LDO_OSC_CTL_Msk, ID601_OTP6_LDO_OSC_CTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR6, _r05, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_ofs_temp(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_OFS_TEMP_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_OFS_TEMP_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r03 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR4, drv_id601_get_crc_func(), &_r03))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r03 = id601_set_field(_r03, ID601_OTP4_OFS_TEMP_Msk, ID601_OTP4_OFS_TEMP_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR4, _r03, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_osc_rctl(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_OSC_RCTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_OSC_RCTL_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r04 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR5, drv_id601_get_crc_func(), &_r04))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r04 = id601_set_field(_r04, ID601_OTP5_OSC_RCTL_Msk, ID601_OTP5_OSC_RCTL_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR5, _r04, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_gain(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_GAIN_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_GAIN_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: ch:%u, trim_code: %u, reg_value: %u", __func__, ch, trim_code, reg_value);

    const uint16_t addr_gain = ID601_ADDR_MIRROR_GAIN_CH01 + ch;
    uint16_t _r_GAIN = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, addr_gain, drv_id601_get_crc_func(), &_r_GAIN))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r_GAIN = id601_set_field(_r_GAIN, ID601_GAIN_CH01_GAIN_CH1_Msk, ID601_GAIN_CH01_GAIN_CH1_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, addr_gain, _r_GAIN, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_offset(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_OFFSET_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = (trim_code >= 256U) ? (trim_code - 256U) : (511U - trim_code); // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_REG_OFFSET_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: ch:%u, trim_code: %u, reg_value: %u", __func__, ch, trim_code, reg_value);

    const uint16_t addr_offset = ID601_ADDR_MIRROR_OFS_CH01 + ch;
    uint16_t _r_OFFSET = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, addr_offset, drv_id601_get_crc_func(), &_r_OFFSET))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r_OFFSET = id601_set_field(_r_OFFSET, ID601_OFFSET_CH01_OFS_CH1_Msk, ID601_OFFSET_CH01_OFS_CH1_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, addr_offset, _r_OFFSET, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_bgr1_tc(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_BGR1_TC_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_CODE_BGR1_TC_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r01 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR2, drv_id601_get_crc_func(), &_r01))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r01 = id601_set_field(_r01, ID601_OTP2_BGR_TC_Msk, ID601_OTP2_BGR_TC_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR2, _r01, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
uint16_t id601_trim_apply_bgr2_tc(uint16_t ch, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    (void)(ch);
    uint16_t ret = 0xFFFFU;

    if (trim_code > ID601_TRIM_CODE_BGR2_TC_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: trim_code out of range: %u", __func__, trim_code);
        USER_ASSERT(0);
    }

    const uint16_t reg_value = trim_code; // refer to ID601_Test_Doc.xlsx
    if (reg_value > ID601_TRIM_CODE_BGR2_TC_MAX)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: reg_value out of range: %u", __func__, reg_value);
        USER_ASSERT(0);
    }

    drv_uart_printf(LOG_LV_DEBUG, "\r\n    [ID601] %s: trim_code: %u, reg_value: %u", __func__, trim_code, reg_value);

    uint16_t _r02 = 0U;
    if (false == id601_read_register (ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR3, drv_id601_get_crc_func(), &_r02))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] %s: Failed to Read Register.", __func__);
        USER_ASSERT(0);
    }
    _r02 = id601_set_field(_r02, ID601_OTP3_BGR2_TC_Msk, ID601_OTP3_BGR2_TC_Pos, reg_value);
    if (true == id601_write_register(ID601_REGISTER_BANK_MIRROR, 1U, ID601_ADDR_MIRROR3, _r02, drv_id601_get_crc_func()))
    {
        ret = reg_value;
    }
    return ret;
}
static bool id601_trim_save_search_registers(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());

    for (uint16_t addr = 0U; addr < ID601_ADDR_MIRROR_MAX_COUNT; ++addr)
    {
        if (false == id601_read_register(ID601_REGISTER_BANK_MIRROR, 1U, addr, drv_id601_get_crc_func(), &gn_id601_trim_search_mirror_regs[addr]))
        {
            return false;
        }
    }
    return true;
}
static void id601_checksum_append_field(uint8_t *checksum, uint16_t *bit_count, uint32_t value, uint8_t width)
{
    for (uint8_t remaining = width; remaining > 0U; --remaining)
    {
        const uint8_t bit = (uint8_t)((value >> (remaining - 1U)) & 1U);
        const uint8_t position = (uint8_t)(7U - (*bit_count % 8U));
        *checksum ^= (uint8_t)(bit << position);
        ++(*bit_count);
    }
}
static bool id601_trim_calculate_otp_checksum(uint8_t *checksum)
{
    if (NULL == checksum)
    {
        return false;
    }

    const uint16_t *mirror = gn_id601_trim_search_mirror_regs;

    uint8_t result = 0U;
    uint16_t bit_count = 0U;

    /* ===== OTP1: 128 bits ===== */

    /* GAIN_CH1~12: 각 7 bits */
    for (uint8_t ch = 0U; ch < 12U; ++ch)
    {
        id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR_GAIN_CH01 + ch], ID601_GAIN_CH01_GAIN_CH1_Msk, ID601_GAIN_CH01_GAIN_CH1_Pos), 7U);
    }

    /* LDO_OSC_CTL: 4 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR6], ID601_OTP6_LDO_OSC_CTL_Msk, ID601_OTP6_LDO_OSC_CTL_Pos), 4U);

    /* LDO_CTL: 4 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR6], ID601_OTP6_LDO_CTL_Msk, ID601_OTP6_LDO_CTL_Pos), 4U);

    /* OFS_CH1~4: 각 9 bits */
    for (uint8_t ch = 0U; ch < 4U; ++ch)
    {
        id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR_OFS_CH01 + ch], ID601_OFFSET_CH01_OFS_CH1_Msk, ID601_OFFSET_CH01_OFS_CH1_Pos), 9U);
    }

    /* ===== OTP2: checksum을 제외한 120 bits ===== */

    /* OFS_CH5~12: 각 9 bits */
    for (uint8_t ch = 0U; ch < 8U; ++ch)
    {
        id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR_OFS_CH05 + ch], ID601_OFFSET_CH01_OFS_CH1_Msk, ID601_OFFSET_CH01_OFS_CH1_Pos), 9U);
    }

    /* OSC_RCTL: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR5], ID601_OTP5_OSC_RCTL_Msk, ID601_OTP5_OSC_RCTL_Pos), 5U);

    /* LDO_DAC_CTL: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR5], ID601_OTP5_LDO_DAC_CTL_Msk, ID601_OTP5_LDO_DAC_CTL_Pos), 5U);

    /* IREF_CTL: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR2], ID601_OTP2_IREF_CTL_Msk, ID601_OTP2_IREF_CTL_Pos), 5U);

    /* BGR_TC: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR2], ID601_OTP2_BGR_TC_Msk, ID601_OTP2_BGR_TC_Pos), 5U);

    /* OFS_TEMP: 4 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR4], ID601_OTP4_OFS_TEMP_Msk, ID601_OTP4_OFS_TEMP_Pos), 4U);

    /* CHIP_INFO: 8 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR_VERSION], ID601_VERSION_VERSION0_Msk, ID601_VERSION_VERSION0_Pos), 8U);

    /* IREF2_CTL: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR3], ID601_OTP3_IREF2_CTL_Msk, ID601_OTP3_IREF2_CTL_Pos), 5U);

    /* BGR2_TC: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR3], ID601_OTP3_BGR2_TC_Msk, ID601_OTP3_BGR2_TC_Pos), 5U);

    /* LDO_BGR2_CTL: 5 bits */
    id601_checksum_append_field(&result, &bit_count, id601_get_field(mirror[ID601_ADDR_MIRROR4], ID601_OTP4_LDO_BGR2_CTL_Msk, ID601_OTP4_LDO_BGR2_CTL_Pos), 5U);

    /* OTP_PG_DONE: 1 bit */
    const uint32_t otp_pg_done = 1U;
    id601_checksum_append_field(&result, &bit_count, otp_pg_done, 1U);

    /* checksum 자신인 OTP2[7:0]은 제외 */
    *checksum = result;
    return true;
}

static bool id601_trim_compare_search_registers(void)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    bool result = true;

    uint8_t expect_checksum = 0U;
    if (false == id601_trim_calculate_otp_checksum(&expect_checksum))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] Failed to calculate OTP checksum");
        return false;
    }

    uint16_t mirror_reboot[ID601_ADDR_MIRROR_MAX_COUNT] = { 0U };

    // 1. read mirror registers after power reboot
    for (uint16_t addr = 0U; addr < ID601_ADDR_MIRROR_MAX_COUNT; ++addr)
    {
        if (false == id601_read_register(ID601_REGISTER_BANK_MIRROR, 1U, addr, drv_id601_get_crc_func(), &mirror_reboot[addr]))
        {
            return false;
        }
    }

    // 2. compare mirror registers with the saved ones
    for (uint16_t addr = 0U; addr < ID601_ADDR_MIRROR_MAX_COUNT; ++addr)
    {
        uint16_t expected = gn_id601_trim_search_mirror_regs[addr];
        uint16_t actual = mirror_reboot[addr];

        if (ID601_ADDR_MIRROR1 == addr)
        {
            expected = expect_checksum;
            actual = id601_get_field(actual, ID601_OTP1_OTP_CRC_CHECKSUM_Msk, ID601_OTP1_OTP_CRC_CHECKSUM_Pos);
        }

        if (actual != expected)
        {
            drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] OTP MISMATCH: addr 0x%02X reboot=0x%03X saved=0x%03X", addr, actual, expected);
            result = false;
        }
        else
        {
            drv_uart_printf(LOG_LV_INFO,  "\r\n    [ID601] OTP MATCH:    addr 0x%02X reboot=0x%03X saved=0x%03X", addr, actual, expected);
        }
    }
    return result;
}

bool id601_manual_trim_setup(uint16_t trim_list, uint16_t p1p2, uint16_t channel)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    bool result = true;

    switch (trim_list)
    {
        case TRIM_LIST_IREF1:
        {
            result = id601_trim_setup_iref1();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] IREF1 Setup");
            break;
        }
        case TRIM_LIST_IREF2:
        {
            result = id601_trim_setup_iref2();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] IREF2 Setup");
            break;
        }
        case TRIM_LIST_LDO_DET:
        {
            result = id601_trim_setup_ldo_det();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DET Setup");
            break;
        }
        case TRIM_LIST_LDO_DIG:
        {
            result = id601_trim_setup_ldo_dig();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DIG Setup");
            break;
        }
        case TRIM_LIST_LDO_DAC:
        {
            result = id601_trim_setup_ldo_dac();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DAC Setup");
            break;
        }
        case TRIM_LIST_LDO_FLL:
        {
            result = id601_trim_setup_ldo_fll();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_FLL Setup");
            break;
        }
        case TRIM_LIST_OFS_TEMP:
        {
            result = id601_trim_setup_ofs_temp();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFS_TEMP Setup");
            if (1U == p1p2)
            {
                result = id601_trim_setup_ofs_temp_o1();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFS_TEMP V1 Setup");
            }
            else if (2U == p1p2)
            {
                result = id601_trim_setup_ofs_temp_o2();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFS_TEMP V2 Setup");
            }
            break;
        }
        case TRIM_LIST_OSC_RCTL:
        {
            result = id601_trim_setup_osc_rctl();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OSC_RCTL Setup");
            break;
        }
        case TRIM_LIST_GAIN:
        {
            result = id601_trim_setup_gain();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] GAIN Setup");
            if (1U == p1p2)
            {
                result = id601_trim_setup_gain_vref1();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] GAIN VREF1 Setup");
            }
            else if (2U == p1p2)
            {
                result = id601_trim_setup_gain_vref2();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] GAIN VREF2 Setup");
            }
            result = id601_set_current_chx((uint16_t)(channel - 1U));
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] GAIN CHANNEL %u Setup", channel);
            break;
        }
        case TRIM_LIST_OFFSET:
        {
            result = id601_trim_setup_offset();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFFSET Setup");
            if (1U == p1p2)
            {
                result = id601_trim_setup_offset_vref1();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFFSET VREF1 Setup");
            }
            else if (2U == p1p2)
            {
                result = id601_trim_setup_offset_vref2();
                drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFFSET VREF2 Setup");
            }
            result = id601_set_current_chx((uint16_t)(channel - 1U));
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFFSET CHANNEL %u Setup", channel);
            break;
        }
        case TRIM_LIST_BGR1:
        {
            result = id601_trim_setup_bgr1();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] BGR1 Setup");
            break;
        }
        case TRIM_LIST_BGR2:
        {
            result = id601_trim_setup_bgr2();
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] BGR2 Setup");
            break;
        }
        default:
        {
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] Invalid trim list: %u", (unsigned)trim_list);
            result = false;
            break;
        }
    }
    return result;
}

bool id601_manual_trim_write(uint16_t trim_list, uint16_t channel, uint16_t trim_code)
{
    USER_ASSERT(1U == drv_id601_get_daisy_length());
    bool result = true;
    uint16_t reg = 0xFFFFU;

    switch (trim_list)
    {
        case TRIM_LIST_IREF1:
        {
            reg = id601_trim_apply_iref1(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] IREF1, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_IREF2:
        {
            reg = id601_trim_apply_iref2(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] IREF2, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_LDO_DET:
        {
            reg = id601_trim_apply_ldo_det(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DET, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_LDO_DIG:
        {
            reg = id601_trim_apply_ldo_dig(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DIG, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_LDO_DAC:
        {
            reg = id601_trim_apply_ldo_dac(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_DAC, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_LDO_FLL:
        {
            reg = id601_trim_apply_ldo_fll(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] LDO_FLL, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_OFS_TEMP:
        {
            reg = id601_trim_apply_ofs_temp(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFS_TEMP, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_OSC_RCTL:
        {
            reg = id601_trim_apply_osc_rctl(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OSC_RCTL, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_GAIN:
        {
            reg = id601_trim_apply_gain((uint16_t)(channel - 1U), trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] GAIN, Ch:%u, Code:%4u, Reg:%4u", channel, trim_code, reg);
            break;
        }
        case TRIM_LIST_OFFSET:
        {
            reg = id601_trim_apply_offset((uint16_t)(channel - 1U), trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] OFFSET, Ch:%u, Code:%4u, Reg:%4u", channel, trim_code, reg);
            break;
        }
        case TRIM_LIST_BGR1:
        {
            reg = id601_trim_apply_bgr1_tc(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] BGR1, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        case TRIM_LIST_BGR2:
        {
            reg = id601_trim_apply_bgr2_tc(0U, trim_code);
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] BGR2, Code:%4u, Reg:%4u", trim_code, reg);
            break;
        }
        default:
        {
            drv_uart_printf(LOG_LV_INFO, "\r\n    [ID601] Invalid trim list: %u", (unsigned)trim_list);
            result = false;
            break;
        }
    }
    if (0xFFFFU == reg)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [ID601] Failed to write trim code: %u", trim_code);
        result = false;
    }
    return result;
}
static const char *trim_get_list_name(trim_list_t list)
{
    if ((unsigned)TRIM_LIST_MAX <= (unsigned)list)
    {
        return "INVALID";
    }

    return gp_trim_list_name[list];
}
static const char *trim_get_unit(trim_list_t list)
{
    switch (list)
    {
        case TRIM_LIST_IREF1:
        case TRIM_LIST_IREF2:
        {
            return "uA";
        }
        case TRIM_LIST_LDO_DET:
        case TRIM_LIST_LDO_DIG:
        case TRIM_LIST_LDO_DAC:
        case TRIM_LIST_LDO_FLL:
        case TRIM_LIST_OFS_TEMP:
        {
            return "V";
        }
        case TRIM_LIST_OSC_RCTL:
        {
            return "MHz";
        }
        case TRIM_LIST_GAIN:
        case TRIM_LIST_OFFSET:
        {
            return "mA";
        }
        default:
        {
            return "";
        }
    }
}
static void trim_make_prefix(char *buffer, size_t size, trim_list_t list, uint16_t ch)
{
    if ((TRIM_LIST_GAIN == list) || (TRIM_LIST_OFFSET == list))
    {
        snprintf(buffer, size, "    [TRIM] [%s] [CH%02u]", trim_get_list_name(list), (unsigned)(ch + 1U));
    }
    else
    {
        snprintf(buffer, size, "    [TRIM] [%s]", trim_get_list_name(list));
    }
}
static inline bool trim_error_handler(thread_data_t *td)
{
    td->step = TRIM_STEP_PWR_OFF;
    td->tout = T_DEFAULT_MS;
    return true;
}

static bool trim_step_none(thread_data_t *td)
{
    (void)td;
    return false;
}

static bool trim_step_initial(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    drv_gpio_clear_id601();
    drv_gpio_id601_vcc(ID601_VCC_3V3);

    if (false == id601_init_tm_entry_mode())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] %s: ID601 TM Entry Mode Failed", __func__);
        return trim_error_handler(td);
    }

    if (false == id601_compare_initial_code())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] %s: ID601 Initial Code Compare Failed.", __func__);
        return false;
    }

    if (false == id601_set_analog_test_mode())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] %s: ID601 Analog Test Mode Failed", __func__);
        return trim_error_handler(td);
    }

    for (uint16_t i = TRIM_LIST_IREF1; i < TRIM_LIST_MAX; i++)
    {
        const uint16_t j_loop = ((TRIM_LIST_GAIN == i) || (TRIM_LIST_OFFSET == i)) ? (12U) : (1U);
        for (uint16_t j = 0U; j < j_loop; ++j)
        {
            if (NULL != gp_trim_apply_code_by_list[i])
            {
                const uint16_t reg_val = gp_trim_apply_code_by_list[i](j, gt_trim_info[i].trim_code[j]);
                if (0xFFFF != reg_val)
                {
                    gt_trim_info[i].reg_val[j] = reg_val;
                }
                else
                {
                    drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Initial trim Write Failed, ch=%u code=%u", trim_get_list_name((trim_list_t)i), __func__, (unsigned)j,(unsigned)gt_trim_info[i].trim_code[j]);
                    return trim_error_handler(td);
                }
            }
        }
    }

    gn_id601_trim_iout_gain = ID601_IOUT_GAIN_MID;
    drv_gpio_id601_iout_gain(gn_id601_trim_iout_gain);

    td->step = TRIM_STEP_SETUP_BY_LIST;
    td->tout = T_STABLE_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_setup_by_list(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);
    USER_ASSERT(TRIM_LIST_NONE < gt_trim_list);
    USER_ASSERT(TRIM_LIST_MAX > gt_trim_list);
    USER_ASSERT(NULL != gp_trim_setup_by_list[gt_trim_list]);

    const uint16_t ch = gt_trim_info[gt_trim_list].ch;
    USER_ASSERT(ch < (sizeof(gt_trim_info[gt_trim_list].repeat) / sizeof(gt_trim_info[gt_trim_list].repeat[0])));
    const bool repeat = gt_trim_info[gt_trim_list].repeat[ch];

    if (false == gp_trim_setup_by_list[gt_trim_list]())
    {
        return trim_error_handler(td);
    }

    switch (gt_trim_list)
    {
        case TRIM_LIST_IREF1:
        case TRIM_LIST_IREF2:
        case TRIM_LIST_LDO_DET:
        case TRIM_LIST_LDO_DIG:
        case TRIM_LIST_LDO_DAC:
        case TRIM_LIST_LDO_FLL:
        {
            break;
        }
        case TRIM_LIST_OFS_TEMP:
        {
            if (false == repeat)
            {
                if (false == id601_trim_setup_ofs_temp_o1())
                {
                    return trim_error_handler(td);
                }
            }
            else
            {
                if (false == id601_trim_setup_ofs_temp_o2())
                {
                    return trim_error_handler(td);
                }
            }
            break;
        }
        case TRIM_LIST_OSC_RCTL:
        {
            break;
        }
        case TRIM_LIST_GAIN:
        case TRIM_LIST_OFFSET:
        {
            drv_gpio_id601_vled(ID601_VLED_ON);
            drv_gpio_id601_ch_demux(ch);
            if (false == id601_set_current_chx(ch))
            {
                return trim_error_handler(td);
            }
            ads114s08_set_input_mux(ADS_DEV_1, ADS_DEV1_AIN00_ID601_IOUT, ADS_INPUT_N_GND);

            trim_setup_func_t fp_init = NULL;
            if (TRIM_LIST_GAIN == gt_trim_list)
            {
                fp_init = (false == repeat) ? (id601_trim_setup_gain_vref1) : (id601_trim_setup_gain_vref2);
            }
            else
            {
                fp_init = (false == repeat) ? (id601_trim_setup_offset_vref1) : (id601_trim_setup_offset_vref2);
            }

            if (NULL == fp_init)
            {
                USER_ASSERT(false);
            }
            if (false == fp_init())
            {
                return trim_error_handler(td);
            }
            break;
        }
        default:
        {
            USER_ASSERT(false);
        }
    }
    td->step = TRIM_STEP_START_MEASURE;
    td->tout = T_STABLE_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_vsync_stop(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_start_measure(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);
    USER_ASSERT(TRIM_LIST_NONE < gt_trim_list);
    USER_ASSERT(TRIM_LIST_MAX > gt_trim_list);

    switch (gt_trim_list)
    {
        case TRIM_LIST_IREF1:
        case TRIM_LIST_IREF2:
        case TRIM_LIST_LDO_DET:
        case TRIM_LIST_LDO_DIG:
        case TRIM_LIST_LDO_DAC:
        case TRIM_LIST_LDO_FLL:
        case TRIM_LIST_OFS_TEMP:
        {
            mcu_adc_set_conversion_enable(true);
            td->tout = T_MEASURE_DONE_MCU_ADC_MS;
            break;
        }
        case TRIM_LIST_OSC_RCTL:
        {
            mcu_tim_set_conversion_enable(true);
            td->tout = T_MEASURE_DONE_MCU_TIM_MS;
            break;
        }
        case TRIM_LIST_GAIN:
        case TRIM_LIST_OFFSET:
        {
            ads114s08_set_conversion_enable(ADS_DEV_1, true);
            td->tout = T_MEASURE_DONE_ADS_ADC_MS;
            break;
        }
        default:
        {
            USER_ASSERT(false);
        }
    }
    td->step = TRIM_STEP_GET_MEASURED_VALUE;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_get_measured_value(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);
    USER_ASSERT(TRIM_LIST_NONE < gt_trim_list);
    USER_ASSERT(TRIM_LIST_MAX > gt_trim_list);

    trim_info_t* trim_info = &gt_trim_info[gt_trim_list];

    const uint16_t ch = trim_info->ch;
    USER_ASSERT(ch < (sizeof(trim_info->repeat) / sizeof(trim_info->repeat[0])));
    const bool repeat = trim_info->repeat[ch];

    bool conversion_success = false;

    switch (gt_trim_list)
    {
        case TRIM_LIST_IREF1:
        case TRIM_LIST_IREF2:
        case TRIM_LIST_LDO_DET:
        case TRIM_LIST_LDO_DIG:
        case TRIM_LIST_LDO_DAC:
        case TRIM_LIST_LDO_FLL:
        case TRIM_LIST_OFS_TEMP:
        {
            if (true == mcu_adc_wait_conversion_complete())
            {
                const uint32_t adc_value = mcu_adc_get_average_conversion();
                const float voltage_mv = mcu_adc_conversion_adc_to_mvoltage(adc_value);
                drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] MEASURE: MCU ADC=%lu voltage=%.2f mV", trim_get_list_name(gt_trim_list), (unsigned long)adc_value, (double)voltage_mv);

                const bool is_ref = ((TRIM_LIST_IREF1 == gt_trim_list) || (TRIM_LIST_IREF2 == gt_trim_list)) ? (true) : (false);
                trim_info->tmp_value[ch][repeat] = (true == is_ref) ? (CONST_MA_to_UA(voltage_mv / HW_ID601_IREF_SENSE_OHM)) : (CONST_MV_to_V(voltage_mv));
                conversion_success = true;
            }
            break;
        }
        case TRIM_LIST_OSC_RCTL:
        {
            if (true == mcu_tim_wait_conversion_complete())
            {
                const uint32_t cnt_value = mcu_tim_get_average_conversion();
                const float frequency_hz = mcu_tim_conversion_cnt_to_frequency_Hz(cnt_value);
                drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] MEASURE: Timer CNT=%lu frequency=%.2f Hz", trim_get_list_name(gt_trim_list), (unsigned long)cnt_value, (double)frequency_hz);
                trim_info->tmp_value[ch][repeat] = CONST_Hz_to_MHz(frequency_hz * ID601_FREQ_DIV_INTERNAL_RATIO * ID601_FREQ_DIV_HW_RATIO);
                conversion_success = true;
            }
            break;
        }
        case TRIM_LIST_GAIN:
        case TRIM_LIST_OFFSET:
        {
            if (true == ads114s08_wait_conversion_complete())
            {
                int32_t adc_value = ads114s08_get_average_conversion(ADS_DEV_1);
                const float voltage_mv = ads114s08_conversion_adc_to_mvoltage(adc_value);
                drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] MEASURE: ADS ADC=%ld voltage=%.2f mV", trim_get_list_name(gt_trim_list), (long)adc_value, (double)voltage_mv);
                switch (gn_id601_trim_iout_gain)
                {
                    case ID601_IOUT_GAIN_LOW:
                    {
                        trim_info->tmp_value[ch][repeat] = HW_ID601_IOUT_MV_TO_MA_LOW(voltage_mv);
                        break;
                    }
                    case ID601_IOUT_GAIN_MID:
                    {
                        trim_info->tmp_value[ch][repeat] = HW_ID601_IOUT_MV_TO_MA_MID(voltage_mv);
                        break;
                    }
                    case ID601_IOUT_GAIN_HIGH:
                    {
                        trim_info->tmp_value[ch][repeat] = HW_ID601_IOUT_MV_TO_MA_HIGH(voltage_mv);
                        break;
                    }
                    default:
                    {
                        USER_ASSERT(false);
                    }
                }
                conversion_success = true;
            }
            break;
        }
        default:
        {
            USER_ASSERT(false);
        }
    }

    if (false == conversion_success)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Conversion failed. Trimming stopped", trim_get_list_name(gt_trim_list), __func__);
        return trim_error_handler(td);
    }
    else
    {
        if (REPEAT_FIRST == repeat)
        {
            td->step = TRIM_STEP_SETUP_BY_LIST;
            trim_info->repeat[ch] = REPEAT_SECOND;
        }
        else
        {
            td->step = TRIM_STEP_JUDGE_RANGE_UPDATE_REGISTER;
            trim_info->repeat[ch] = REPEAT_FIRST;

            const float first_val = trim_info->tmp_value[ch][REPEAT_FIRST];
            const float second_val = trim_info->tmp_value[ch][REPEAT_SECOND];

            if ((TRIM_LIST_OFS_TEMP == gt_trim_list) || (TRIM_LIST_GAIN == gt_trim_list))
            {
                trim_info->value[ch] = GET_DELTA(first_val, second_val);
            }
            else
            {
                trim_info->value[ch] = GET_AVERAGE(first_val, second_val);
            }
        }
        td->tout = T_DEFAULT_MS;
    }

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_judge_range_update_register(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);
    USER_ASSERT(TRIM_LIST_NONE < gt_trim_list);
    USER_ASSERT(TRIM_LIST_MAX > gt_trim_list);

    trim_info_t *trim_info = &gt_trim_info[gt_trim_list];

    const uint16_t ch = trim_info->ch;
    const uint16_t channel_count = ((TRIM_LIST_GAIN == gt_trim_list) || (TRIM_LIST_OFFSET == gt_trim_list)) ? (12U) : (1U);
    if (ch >= channel_count)
    {
        return trim_error_handler(td);
    }
    trim_search_t *search = &trim_info->search[ch];
    const uint16_t now_code = trim_info->trim_code[ch];

    const float measured = trim_info->value[ch];
    const float target = gf_trim_tolerance[gt_trim_list][TRIM_RANGE_TARGET];
    const float lower_limit = gf_trim_tolerance[gt_trim_list][TRIM_RANGE_LOWER];
    const float upper_limit = gf_trim_tolerance[gt_trim_list][TRIM_RANGE_UPPER];
    const float error = measured - target;
    const float abs_error = (error >= 0.0f) ? error : -error;

    char prefix[48];
    trim_make_prefix(prefix, sizeof(prefix), gt_trim_list, ch);
    const char *unit = trim_get_unit(gt_trim_list);

    if ((now_code > gn_trim_code_max[gt_trim_list]) || (lower_limit > upper_limit) || !isfinite(measured) || !isfinite(target) || !isfinite(lower_limit) || !isfinite(upper_limit) || !isfinite(error) || !isfinite(abs_error))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Invalid trim data, ch=%u code=%u", trim_get_list_name(gt_trim_list), __func__, (unsigned)ch, (unsigned)now_code);
        return trim_error_handler(td);
    }

    const trim_apply_code_func_t apply_code = gp_trim_apply_code_by_list[gt_trim_list];

    if (NULL == apply_code)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Trim apply function missing", trim_get_list_name(gt_trim_list), __func__);
        return trim_error_handler(td);
    }

    if (true == search->searched)
    {
        if ((now_code != search->best_code) || (trim_info->reg_val[ch] != search->best_reg) || (measured < lower_limit) || (measured > upper_limit))
        {
            if ((now_code != search->best_code) || (trim_info->reg_val[ch] != search->best_reg))
            {
                drv_uart_printf(LOG_LV_ERROR, "\r\n%s FAIL:  code=%u expected_code=%u reg=%3u expected_reg=%3u", prefix, (unsigned)now_code, (unsigned)search->best_code, (unsigned)trim_info->reg_val[ch], (unsigned)search->best_reg);
            }
            else
            {
                drv_uart_printf(LOG_LV_ERROR, "\r\n%s FAIL:  measured=%.3f %s range=[%.3f, %.3f] %s", prefix, (double)measured, unit, (double)lower_limit, (double)upper_limit, unit);
            }
            return trim_error_handler(td);
        }
        drv_uart_printf(LOG_LV_INFO, "\r\n%s PASS:  trials=%u code=%u reg=%3u measured=%.3f %s", prefix, (unsigned)search->attempts, (unsigned)now_code, (unsigned)trim_info->reg_val[ch], (double)measured, unit);
        if ((ch + 1U) < channel_count)
        {
            ++trim_info->ch;
            td->step = TRIM_STEP_SETUP_BY_LIST;
        }
        else if ((gt_trim_list + 1U) < TRIM_LIST_MAX)
        {
            gt_trim_list = (trim_list_t)(gt_trim_list + 1U);
            td->step = TRIM_STEP_SETUP_BY_LIST;
        }
        else
        {
            td->step = TRIM_STEP_PREPARE_EFUSE;
        }

        td->tout = T_STABLE_MS;
        return true;
    }

    if (false == search->initialized)
    {
        drv_uart_printf(LOG_LV_INFO, "\r\n\r\n%s START: target=%.3f %s range=[%.3f, %.3f] %s", prefix, (double)target, unit, (double)lower_limit, (double)upper_limit, unit);

        search->low = 0U; // smallest possible code
        search->high = gn_trim_code_max[gt_trim_list]; // biggest possible code
        search->best_code = now_code; // initial code
        search->best_error = abs_error;
        search->best_reg = trim_info->reg_val[ch];
        search->attempts = 0U;
        search->searched = false;
        search->initialized = true;
    }

    if (abs_error < search->best_error)
    {
        search->best_error = abs_error;
        search->best_code = now_code;
        search->best_reg = trim_info->reg_val[ch];
    }

    ++search->attempts;

    drv_uart_printf(LOG_LV_INFO, "\r\n%s TRIAL: n=%u code=%u measured=%.3f %s error=%+.3f %s", prefix, (unsigned)search->attempts, (unsigned)now_code, (double)measured, unit, (double)error, unit);

    if (measured < target)
    {
        search->low = (int32_t)now_code + 1; // increase the lower bound since measured is less than target
    }
    else if (measured > target)
    {
        search->high = (int32_t)now_code - 1; // decrease the upper bound since measured is greater than target
    }
    else
    {
        search->low = search->high + 1;
    }

    uint16_t next_code = 0xFFFFU;
    bool next_verifying = false;

    if (search->low <= search->high)
    {
        next_code = (uint16_t)(search->low + (search->high - search->low) / 2);
    }
    else
    {
        next_code = search->best_code;
        next_verifying = true;
    }

    const uint16_t reg_val = apply_code(ch, next_code);

    if (UINT16_MAX == reg_val)
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Trim register Write Failed, ch=%u code=%u", trim_get_list_name(gt_trim_list), __func__, (unsigned)ch, (unsigned)next_code);
        return trim_error_handler(td);
    }

    trim_info->trim_code[ch] = next_code;
    trim_info->reg_val[ch] = reg_val;
    search->searched = next_verifying;

    td->step = TRIM_STEP_SETUP_BY_LIST;
    td->tout = T_STABLE_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_prepare_efuse(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    if (false == id601_trim_save_search_registers())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] %s: Failed to save mirror registers", __func__);
        return trim_error_handler(td);
    }

    if (true == gb_id601_efuse_burn)
    {
        drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] [OTP]: BURNING");
        drv_gpio_id601_vcc(ID601_VCC_5V5); // should check time for VDD ramp-up (3.3V -> 5.5V)
        td->step = TRIM_STEP_START_EFUSE;
        td->tout = T_RAMP_UP_MS;
    }
    else
    {
        drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] [OTP]: SKIPPED");
        td->step = TRIM_STEP_LOG_SUMMARY;
        td->tout = T_DEFAULT_MS;
    }
    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_start_efuse(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    if (false == id601_set_trim_efuse_mode())
    {
        return trim_error_handler(td);
    }
    td->step = TRIM_STEP_END_EFUSE;
    td->tout = T_FUSING_DONE_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_end_efuse(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    uint16_t try_cnt = 1U;

    while (1)
    {
        uint16_t _r3D = 0U;
        if (!id601_read_register(ID601_REGISTER_BANK_GENERAL, 1U, ID601_ADDR_GENERAL_OTP_RD_PROG, drv_id601_get_crc_func(), &_r3D))
        {
            return trim_error_handler(td);
        }
        const bool done = (1U == id601_get_field(_r3D, ID601_OTP_RD_PROG_OTP_PG_DONE_Msk, ID601_OTP_RD_PROG_OTP_PG_DONE_Pos));
        drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] [PG: %s] (_r3D: 0x%03X, try: %u)", done ? "DONE" : "NOT YET", _r3D, try_cnt);
        osDelay(500U);
        if (done)
        {
            break;
        }
        ++try_cnt;
    }

    drv_gpio_id601_vcc(ID601_VCC_OFF); // should check time for VDD ramp-down (5.5V -> 0V)
    td->step = TRIM_STEP_PWR_REBOOT;
    td->tout = T_RAMP_DOWN_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_pwr_reboot(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    drv_gpio_clear_id601();
    drv_gpio_id601_vcc(ID601_VCC_3V3);

    if (false == id601_init_after_efuse_mode())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] %s: ID601 After Efuse Mode Failed", __func__);
        return trim_error_handler(td);
    }

    td->step = TRIM_STEP_VERIFY_OTP_DUMP;
    td->tout = T_RAMP_DOWN_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_verify_otp_dump(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    if (false == id601_trim_compare_search_registers())
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [OTP VERIFY]: FAIL");
        return trim_error_handler(td);
    }
    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] [OTP VERIFY]: PASS");

    td->step = TRIM_STEP_LOG_SUMMARY;
    td->tout = T_RAMP_DOWN_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_log_summary(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] [LOG]");
    drv_uart_printf(LOG_LV_INFO, "\r\n        %-10s %4s %4s %5s %5s %10s", "ITEM", "UNIT", "CH", "CODE", "REG", "VALUE");

    for (uint16_t list = TRIM_LIST_IREF1; list < TRIM_LIST_MAX; ++list)
    {
        const trim_info_t *info = &gt_trim_info[list];
        const char *list_name = trim_get_list_name((trim_list_t)list);
        const char *unit = trim_get_unit((trim_list_t)list);

        const bool has_channel = ((TRIM_LIST_GAIN == list) || (TRIM_LIST_OFFSET == list)) ? (true) : (false);
        const uint8_t max_ch = (has_channel) ? (12U) : (1U);

        for (uint8_t ch = 0U; ch < max_ch; ++ch)
        {
            char channel[4] = "-";
            if (has_channel)
            {
                snprintf(channel, sizeof(channel), "%2u", (unsigned)(ch + 1U));
            }
            drv_uart_printf(LOG_LV_INFO, "\r\n        %-10s %4s %4s %5u %5u %10.3f", list_name, unit, channel, (unsigned)info->trim_code[ch], (unsigned)info->reg_val[ch], (double)info->value[ch]);
        }
    }

    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] COMPLETE: PASS, eFUSE programming: %s", (true == gb_id601_efuse_burn) ? ("COMPLETE") : ("SKIPPED"));

    td->step = TRIM_STEP_PWR_OFF;
    td->tout = T_DEFAULT_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return true;
}

static bool trim_step_pwr_off(thread_data_t *td)
{
    USER_ASSERT(NULL != td);
    USER_ASSERT(NULL != td->func);
    USER_ASSERT(0U != td->tout);

    drv_gpio_clear_id601();

    drv_uart_printf(LOG_LV_INFO, "\r\n    [TRIM] Power Off");

    td->step = TRIM_STEP_NONE;
    td->tout = T_DEFAULT_MS;

    #ifdef RTOS_TIME_DEBUG
        LL_GPIO_TogglePin(DEBUG1_GPIO_Port, DEBUG1_Pin);
        drv_uart_printf(LOG_LV_DEBUG, "\r\n    [TRIM] [%s] %s: Next execution in %u ms", trim_get_list_name(gt_trim_list), __func__, (unsigned)td->tout);
    #endif
    return false; // Power off step always returns false to indicate termination of the trim process
}

void id601_trim_clear_parameters(thread_data_t *td)
{
    USER_ASSERT(NULL != td);

    drv_gpio_clear_id601();
    drv_tim_vsync_stop();
    drv_tim_test_vsync_stop();

    for (uint16_t i = 0U; i < ID601_ADDR_MIRROR_MAX_COUNT; ++i)
    {
        gn_id601_trim_search_mirror_regs[i] = gn_id601_mirror_regs_initial_code[i];
    }

    gt_trim_list = TRIM_LIST_NONE;

    memset(gt_trim_info, 0, sizeof(gt_trim_info)); //flush all trim information

    for (uint16_t list = TRIM_LIST_IREF1; list < TRIM_LIST_MAX; ++list)
    {
        const uint16_t channel_max = ((TRIM_LIST_GAIN == list) || (TRIM_LIST_OFFSET == list)) ? (12U) : (1U);
        const uint16_t initial_code = ((gn_trim_code_max[list] + 1U) >> 1U);
        for (uint16_t ch = 0U; ch < channel_max; ++ch)
        {
            gt_trim_info[list].trim_code[ch] = initial_code; // Set initial trim code to the midpoint of the allowable range
        }
    }

    td->step = TRIM_STEP_NONE;
    td->func = trim_step_none;
    td->tout = 10U;
}

void id601_trim_start(thread_data_t *td)
{
    USER_ASSERT(NULL != td);

    id601_trim_clear_parameters(td);

    gt_trim_list = TRIM_LIST_IREF1;

    td->step = TRIM_STEP_INITIAL;
    td->tout = 10U;
    td->func = trim_step_initial;
}

bool id601_trim_process(thread_data_t *td)
{
    USER_ASSERT(NULL != td);

    const uint32_t step = td->step;
    if ((TRIM_STEP_MAX <= step) || (NULL == gp_trim_step_handlers[step]))
    {
        drv_uart_printf(LOG_LV_ERROR, "\r\n    [TRIM] [%s] %s: Invalid trim step=%u", trim_get_list_name(gt_trim_list), __func__, (unsigned)step);
        return false;
    }

    return gp_trim_step_handlers[step](td);
}
/* USER CODE END 0 */
