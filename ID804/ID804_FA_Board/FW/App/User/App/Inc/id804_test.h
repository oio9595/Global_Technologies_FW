/* USER CODE BEGIN Header */
/*
    * File:   test.h
    * Author: GT
    *
    * Created on 2026. 09. 04.
    */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __TEST_H__
#define __TEST_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* 1. C standard library headers (Alphabetical order) */
#include <stdbool.h>
/* 2. Project internal / System-related headers */

/* USER CODE END Includes */

/* Private defines -----------------------------------------------------------*/
/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
typedef enum
{
    ID804_STRIP_LVDS,
    ID804_STRIP_CAN
} id804_strip_mode_t;

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/

/* USER CODE BEGIN EFP */
extern void id804_test_iih_iil(void);
extern void id804_test_v_temp_sen(void);
extern void id804_test_v_bgr(void);
extern void id804_test_1v5_ldo(void);
extern void id804_test_osc(void);
extern void id804_test_adc_gain(void);
extern void id804_test_adc_temp(void);
extern void id804_test_driver_r(void);
extern void id804_test_driver_g(void);
extern void id804_test_driver_b(void);
extern void id804_test_deepsleep(void);
extern void id804_test_sleep(void);
extern void id804_test_active(void);
extern void id804_test_por(void);
extern void id804_test_protocol_1p8_mhz(void);
extern void id804_test_protocol_2p0_mhz(void);
extern void id804_test_protocol_2p2_mhz(void);
extern void id804_test_protocol_can(void);
extern void id804_test_protocol_lvds(void);
extern void id804_test_vdd_osc(void);
extern void id804_test_uvlo(void);
extern void id804_test_r_open(void);
extern void id804_test_g_open(void);
extern void id804_test_b_open(void);
extern void id804_test_r_short(void);
extern void id804_test_g_short(void);
extern void id804_test_b_short(void);
extern void id804_test_sio1_se(void);
extern void id804_test_sio2_se(void);
extern void id804_test_sio1_lvds(void);
extern void id804_test_sio2_lvds(void);

extern void id804_strip_init_type_LVDS(void);
extern void id804_strip_init_type_CAN(void);

extern bool id804_strip_queue_init(void);
extern bool id804_strip_request(void);
extern bool id804_strip_change(void);
extern void id804_strip_init_task(void);
/* USER CODE END EFP */

#ifdef __cplusplus
}
#endif

#endif /* __TEST_H__ */
