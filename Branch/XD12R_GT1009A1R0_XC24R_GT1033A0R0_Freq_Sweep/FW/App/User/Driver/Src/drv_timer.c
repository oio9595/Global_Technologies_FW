#include "main.h"
#include <stdint.h>
#include <stdbool.h>

#include "drv_xd12.h"
#include "drv_xc24.h"
#include "drv_timer.h"
#include "comm_debugging.h"
#include "ldim_conversion.h"

#define SVSYNC_PHASE_GREEN      (1U)
#define SVSYNC_PHASE_BLUE       (0U)

#define SVSYNC_VSYNC_MASK_H_US  (4U)
#define SVSYNC_VSYNC_MASK_L_US  (4U)
#define SVSYNC_GATING_TIME_US   (10U)
#define SVSYNC_CYCLE            (2U)
#define SVSYNC_SIZE             (XD_SV_NO)
#define SVSYNC_TOTAL_CYCLE      (SVSYNC_CYCLE * SVSYNC_SIZE)

#define SVSYNC_RED_FREQ         (11520U)
#define SVSYNC_GREEN_FREQ       (6400U)
#define SVSYNC_BLUE_FREQ        (9600U)

typedef struct tag_RW_INFO
{
    uint16_t rw_addr;
    uint16_t rw_data;
    bool read_flag;
    bool write_flag;
    uint8_t addr_type;
} rw_info_t;

static bool gb_vsync_out_running;
static bool gb_vsync_out_for_test;

static bool gb_fault_read_flag;

static bool gb_xd_xc_rw_flag;
static rw_info_t gt_xd_rw_info;
static rw_info_t gt_xc_rw_info;

static bool gb_freq_measure_flag;

static bool gb_vsync_out_flag;
static uint8_t gn_svsync_count;

bool gb_vsync_change_flag;
bool gb_vsync_change_dir_flag;

static uint32_t gn_vsync_freq_period_120_to_100_val[21] =
{
49999,50419,50846,51281,51723,52173,52631,53096,53570,54053,54544,55045,55555,56074,56603,57142,57691,58251,58823,59405,59999,
};

static uint32_t gn_vsync_freq_period_100_to_120_val[21] =
{
59999,59405,58823,58251,57691,57142,56603,56074,55555,55045,54544,54053,53570,53096,52631,52173,51723,51281,50846,50419,49999,
};

static float gf_svsync_sub_green_freq;
static uint32_t gn_svsync_sub_green_period;
static float gf_svsync_sub_blue_freq;
static uint32_t gn_svsync_sub_blue_period;
static uint32_t gn_svsync_sub_duty;

static bool gb_ldim_blk_xform_flag;
static uint16_t gn_ldim_blk_xform_idx;

static void tim_read_write_xd(void);
static void tim_read_write_xc(void);

static inline void tim_update_vsync_out_freq(void)
{
    LL_TIM_SetPrescaler(TIM8, TIM8_PRESCALER);
    LL_TIM_SetAutoReload(TIM8, TIM8_PERIOD);
}

static inline void tim_update_svsync_out_freq(void)
{
    gf_svsync_sub_green_freq = SVSYNC_GREEN_FREQ;
    gf_svsync_sub_blue_freq = SVSYNC_BLUE_FREQ;

    gn_svsync_sub_green_period = TIM3_PERIOD_HZ(gf_svsync_sub_green_freq);
    gn_svsync_sub_blue_period = TIM3_PERIOD_HZ(gf_svsync_sub_blue_freq);

    gn_svsync_sub_duty = SVSYNC_OUT_PULSE(SVSYNC_GATING_TIME_US);
}

static void tim_svsync_timer_start(void)
{
    LL_TIM_SetCounter(TIM3, 0);
    LL_TIM_ClearFlag_UPDATE(TIM3);
    LL_TIM_SetAutoReload(TIM3, TIM3_PERIOD_HZ((CONST_HZ_TO_MHZ) /(SVSYNC_VSYNC_MASK_H_US + SVSYNC_VSYNC_MASK_L_US)));
    LL_TIM_OC_SetCompareCH1(TIM3, SVSYNC_OUT_PULSE(SVSYNC_VSYNC_MASK_H_US));
    LL_TIM_EnableCounter(TIM3);

    tim_update_svsync_out_freq();

    gn_svsync_count = 0U;
}

static void tim_svsync_timer_stop(void)
{
    LL_TIM_OC_SetCompareCH1(TIM3, 0U);
    LL_TIM_DisableCounter(TIM3);

    gn_svsync_count = 0U;
}

void tim_vsync_out_start(void)
{
    tim_update_vsync_out_freq();

    LL_TIM_OC_SetCompareCH2(TIM8, VSYNC_OUT_PULSE);
    LL_TIM_EnableIT_UPDATE(TIM8);
    LL_TIM_EnableCounter(TIM8);

    gb_vsync_out_running = true;
}

void tim_vsync_out_stop(void)
{
    LL_TIM_OC_SetCompareCH2(TIM8, 0U);
    LL_TIM_DisableCounter(TIM8);

    gb_vsync_out_running = false;
}

void tim_vsync_out_for_test_start(void)
{
    tim_update_vsync_out_freq();

    LL_TIM_OC_SetCompareCH2(TIM8, VSYNC_OUT_PULSE);
    LL_TIM_EnableIT_UPDATE(TIM8);
    LL_TIM_EnableCounter(TIM8);

    gb_vsync_out_for_test = true;
}

void tim_vsync_out_for_test_stop(void)
{
    LL_TIM_OC_SetCompareCH2(TIM8, 0U);
    LL_TIM_DisableCounter(TIM8);

    gb_vsync_out_for_test = false;
}

void tim_fllsync_start(void)
{
    LL_TIM_SetPrescaler(TIM4, TIM4_PRESCALER);
    LL_TIM_SetAutoReload(TIM4, TIM4_PERIOD);
    FLLSYNC_ENABLE();
    LL_TIM_SetCounter(TIM4, 0U);
    LL_TIM_OC_SetCompareCH2(TIM4, FLLSYNC_OUT_PULSE);
    LL_TIM_CC_EnableChannel(TIM4, LL_TIM_CHANNEL_CH1);
    LL_TIM_EnableCounter(TIM4);
}

void tim_fllsync_stop(void)
{
    FLLSYNC_DISABLE();
    LL_TIM_DisableCounter(TIM4);
    LL_TIM_CC_DisableChannel(TIM4, LL_TIM_CHANNEL_CH1);
    LL_TIM_SetCounter(TIM4, 0U);
}

void tim_svsync_out_handler(void)
{
    uint32_t period = 0U;
    uint32_t CompareValue = 0U;

    ++gn_svsync_count;

    uint32_t phase = (gn_svsync_count % SVSYNC_CYCLE);
    //uint32_t phase = (gn_svsync_count & (SVSYNC_CYCLE - 1U));

    switch(phase)
    {
        case SVSYNC_PHASE_GREEN:
        {
            period = gn_svsync_sub_green_period;
            CompareValue = gn_svsync_sub_duty;
            break;
        }
        case SVSYNC_PHASE_BLUE:
        {
            period = gn_svsync_sub_blue_period;
            CompareValue = gn_svsync_sub_duty;
            break;
        }
        default:
        {
            FATAL_INVALID_INPUT(phase);
            break;
        }
    }

    LL_TIM_SetAutoReload(TIM3, period);
    LL_TIM_OC_SetCompareCH1(TIM3, CompareValue);

    if((SVSYNC_TOTAL_CYCLE + 0U) == gn_svsync_count)
    {
        us_delay(21U);
        tim_svsync_timer_stop();
    }
}

void tim_vsync_out_handler(void)
{
    if (gb_vsync_out_for_test == true)
    {
#if (XD_SYNC_MODE == XD_SYNC_MODE_CMD)
        xd12_syncgen();
#elif (XD_SYNC_MODE == XD_SYNC_MODE_SVI)
        tim_svsync_timer_start();
#else
        #error "XD_SYNC_MODE is not defined"
#endif
    }
    else
    {
#if (XD_CONTROL_TYPE == XD_CONTROLLED_MCU)
    #if (XD_SYNC_MODE == XD_SYNC_MODE_CMD)
        xd12_syncgen();
    #elif (XD_SYNC_MODE == XD_SYNC_MODE_SVI)
    #else
        #error "XD_SYNC_MODE is not defined"
    #endif
        tim_svsync_timer_start();
#elif (XD_CONTROL_TYPE == XD_CONTROLLED_XC24)
        // nothing to do
#else
        #error "XD_CONTROL_TYPE is not defined"
#endif
        gb_vsync_out_flag = true;
    }
}

void tim_vsync_out_process(void)
{
    static uint32_t vsync_tick = 0U;
    if (true == gb_vsync_out_flag)
    {
        gn_ldim_blk_xform_idx = 0U;
        gb_ldim_blk_xform_flag = true;
        gb_vsync_out_flag = false;
    }

    if (true == gb_ldim_blk_xform_flag)
    {
        block_color_t* p_blk_color_tbl = ldim_get_block_color_buffer();
        ldim_conversion_block_to_ldim(gn_ldim_blk_xform_idx, p_blk_color_tbl[gn_ldim_blk_xform_idx].r, p_blk_color_tbl[gn_ldim_blk_xform_idx].g, p_blk_color_tbl[gn_ldim_blk_xform_idx].b);
        ++gn_ldim_blk_xform_idx;
        if (LDIM_BLK_SIZE == gn_ldim_blk_xform_idx)
        {
            // xd12_ld_transfer();
            gb_ldim_blk_xform_flag = false;
            gn_ldim_blk_xform_idx = 0U;
            gb_xd_xc_rw_flag = true;
        }
    }

    if (true == gb_xd_xc_rw_flag)
    {
        tim_read_write_xd();
        tim_read_write_xc();

        gb_xd_xc_rw_flag = false;
        gb_fault_read_flag = true;
    }

    if (true == gb_fault_read_flag)
    {
        // xd12_fault_readout();
        gb_fault_read_flag = false;
        gb_freq_measure_flag = true;
    }

    if (true == gb_freq_measure_flag)
{
    static uint32_t vsync_freq_test_tick = 0U;
    static uint32_t post_change_frames = 0U;
    static uint32_t vsync_freq_period_val = 0U;
    bool measure_freq = false;

    if (true == gb_vsync_change_flag)
    {
        if (true == gb_vsync_change_dir_flag) // 100 -> 120 Hz
        {
            vsync_freq_period_val =
                gn_vsync_freq_period_100_to_120_val[vsync_freq_test_tick];
        }
        else // 120 -> 100 Hz
        {
            vsync_freq_period_val =
                gn_vsync_freq_period_120_to_100_val[vsync_freq_test_tick];
        }

        LL_TIM_SetAutoReload(TIM8, vsync_freq_period_val);
        measure_freq = true;

        ++vsync_freq_test_tick;
        if (vsync_freq_test_tick >= 21U)
        {
            vsync_freq_test_tick = 0U;
            gb_vsync_change_flag = false;
            post_change_frames = 50U;
        }
    }
    else if (post_change_frames > 0U)
    {
        --post_change_frames;
        measure_freq = true;
    }

    if (true == measure_freq)
    {
        DEBUG_HI();
        mcu_peripheral_tim_input_capture_start();
        float freq_mhz = mcu_peripheral_tim_conversion_freq() * XD_CONST_OSC;

        comm_UART_Printf(LOG_LV_INFO, "\r\n%.2f, %u, %u",
                         (double)freq_mhz,
                         (unsigned int)(vsync_tick++),
                         (unsigned int)vsync_freq_period_val);

        DEBUG_LO();
    }

    gb_freq_measure_flag = false;
}
}

void tim_set_vsync_out_running_flag(bool running)
{
    gb_vsync_out_running = running;
}

bool tim_get_vsync_out_running_flag(void)
{
    return gb_vsync_out_running;
}

static void tim_read_write_xd(void)
{
    if (true == gt_xd_rw_info.read_flag)
    {
        switch (gt_xd_rw_info.addr_type)
        {
            case XD12R_ADDR_TYPE_GENERAL:
            {
                gt_xd_rw_info.rw_data = xd12_read_by_type(gt_xd_rw_info.rw_addr, XD12R_ADDR_TYPE_GENERAL);
                comm_UART_Printf(LOG_LV_INFO, "\r\nXDIC General Read --> [ 0x%02X - 0x%03X ]\r\n\n\rJIG> \0", gt_xd_rw_info.rw_addr, gt_xd_rw_info.rw_data);
                break;
            }
            case XD12R_ADDR_TYPE_MIRROR:
            {
                gt_xd_rw_info.rw_data = xd12_read_by_type(gt_xd_rw_info.rw_addr, XD12R_ADDR_TYPE_MIRROR);
                comm_UART_Printf(LOG_LV_INFO, "\r\nXDIC Mirror Read --> [ 0x%02X - 0x%03X ]\r\n\n\rJIG> \0", gt_xd_rw_info.rw_addr, gt_xd_rw_info.rw_data);
                break;
            }
            default:
            {
                FATAL_INVALID_INPUT(gt_xd_rw_info.addr_type);
                break;
            }
        }
        gt_xd_rw_info.read_flag = false;
    }

    if (true == gt_xd_rw_info.write_flag)
    {
        switch (gt_xd_rw_info.addr_type)
        {
            case XD12R_ADDR_TYPE_GENERAL:
            {
                xd12_write_by_type(gt_xd_rw_info.rw_addr, gt_xd_rw_info.rw_data, XD12R_ADDR_TYPE_GENERAL);
                comm_UART_Printf(LOG_LV_INFO, "\n\rOK\n\rJIG> \0");
                break;
            }
            case XD12R_ADDR_TYPE_MIRROR:
            {
                xd12_write_by_type(gt_xd_rw_info.rw_addr, gt_xd_rw_info.rw_data, XD12R_ADDR_TYPE_MIRROR);
                comm_UART_Printf(LOG_LV_INFO, "\n\rOK\n\rJIG> \0");
                break;
            }
            default:
            {
                FATAL_INVALID_INPUT(gt_xd_rw_info.addr_type);
                break;
            }
        }
        gt_xd_rw_info.write_flag = false;
    }
}

static void tim_read_write_xc(void)
{
    if (true == gt_xc_rw_info.read_flag)
    {
        switch (gt_xc_rw_info.addr_type)
        {
            case XC_RW_GRP1:
            {
                if (gt_xc_rw_info.rw_addr < XC_OTP_BASE_ADDR)
                {
                    gt_xc_rw_info.rw_data = xc24_read_grp1_reg(gt_xc_rw_info.rw_addr, 1U);
                    comm_UART_Printf(LOG_LV_INFO, "\r\nXC GRP1 Read in Vsync--> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                }
                else
                {
                    gt_xc_rw_info.rw_data = xc24_read_otp_control(gt_xc_rw_info.rw_addr - XC_OTP_BASE_ADDR, 1U);
                    comm_UART_Printf(LOG_LV_INFO, "\r\nXC OTP Read in Vsync --> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                }
                break;
            }
            case XC_RW_GRP2:
            {
                gt_xc_rw_info.rw_data = xc24_read_grp2_reg(gt_xc_rw_info.rw_addr, 1U);
                comm_UART_Printf(LOG_LV_INFO, "\r\nXC GRP2 Read in Vsync --> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                break;
            }
            default:
            {
                FATAL_INVALID_INPUT(gt_xc_rw_info.addr_type);
                break;
            }
        }
        gt_xc_rw_info.read_flag = false;
    }

    if (true == gt_xc_rw_info.write_flag)
    {
        switch (gt_xc_rw_info.addr_type)
        {
            case XC_RW_GRP1:
            {
                if (gt_xc_rw_info.rw_addr < XC_OTP_BASE_ADDR)
                {
                    xc24_write_grp1_reg(gt_xc_rw_info.rw_addr, &gt_xc_rw_info.rw_data, 1U);
                    comm_UART_Printf(LOG_LV_INFO, "\r\nXC GRP1 Write in Vsync --> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                }
                else
                {
                    xc24_write_otp_control(gt_xc_rw_info.rw_addr - XC_OTP_BASE_ADDR, &gt_xc_rw_info.rw_data, 1U);
                    comm_UART_Printf(LOG_LV_INFO, "\r\nXC OTP Write in Vsync --> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                }
                break;
            }
            case XC_RW_GRP2:
            {
                xc24_write_grp2_reg(gt_xc_rw_info.rw_addr, &gt_xc_rw_info.rw_data, 1U);
                    comm_UART_Printf(LOG_LV_INFO, "\r\nXC GRP2 Write in Vsync --> [ 0x%02X - 0x%04X ]\r\n\n\rJIG> \0", gt_xc_rw_info.rw_addr, gt_xc_rw_info.rw_data);
                break;
            }
            default:
            {
                FATAL_INVALID_INPUT(gt_xc_rw_info.addr_type);
                break;
            }
        }
        gt_xc_rw_info.write_flag = false;
    }
}

void tim_set_xd_read_info(uint16_t addr, uint8_t addr_type)
{
    gt_xd_rw_info.rw_addr = addr;
    gt_xd_rw_info.read_flag = true;
    gt_xd_rw_info.addr_type = addr_type;
}

void tim_set_xd_write_info(uint16_t addr, uint16_t data, uint8_t addr_type)
{
    gt_xd_rw_info.rw_addr = addr;
    gt_xd_rw_info.rw_data = data;
    gt_xd_rw_info.write_flag = true;
    gt_xd_rw_info.addr_type = addr_type;
}

void tim_set_xc_read_info(uint16_t addr, uint8_t addr_type)
{
    gt_xc_rw_info.rw_addr = addr;
    gt_xc_rw_info.read_flag = true;
    gt_xc_rw_info.addr_type = addr_type;
}

void tim_set_xc_write_info(uint16_t addr, uint16_t data, uint8_t addr_type)
{
    gt_xc_rw_info.rw_addr = addr;
    gt_xc_rw_info.rw_data = data;
    gt_xc_rw_info.write_flag = true;
    gt_xc_rw_info.addr_type = addr_type;
}