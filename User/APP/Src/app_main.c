#include "bsp_delay.h"
#include "main.h"
#include "spi.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_tim.h"
#include "tim.h"

//
#include "app_main.h"
#include "bsp_can.h"
#include "bsp_flash.h"
#include "bsp_led.h"
#include "key_logic.h"
#include "kth7823.h"
#include "m3508_ctrl.h"
#include <stdint.h>

//
#ifndef MOTOR_CTRL_DT

#define MOTOR_CTRL_DT 0.001f // 1ms 控制周期

#endif

// 编码器句柄
KTH7823_HandleTypeDef henc1;
float encoder_angle_deg;

/* 电机控制 */
M3508_Handle_t motor1;
M3508_Handle_t *motors[] = {&motor1};                     // 电机数组
uint8_t motor_count = sizeof(motors) / sizeof(motors[0]); // 电机数量
static void m3508_can_send(uint16_t id, uint8_t *data) {
  BSP_CAN_SendMsg(&hcan2, id, data); // 注册现有CAN发送函数
}

float motor_target = 1.0f;
//
float flash_test_data[10] = {0.0f, 114.0f, 541.0f};
uint8_t flash_read;
uint8_t flash_write;
//
/*
  应用主初始化函数
*/
void App_Main_Init(void) {
  BSP_Delay_Init(&htim7);
  //
  KTH7823_Init(&henc1, &hspi1, SPI1_CS_GPIO_Port, SPI1_CS_Pin, 0, KTH7823_CW);

  /*
  初始化 CAN 总线和电机
  */
  BSP_CAN_Init();
  M3508_ManagerInit(motors, motor_count);
  M3508_Init(&motor1, 1, m3508_can_send);
  M3508_PID_Params_t speed_pid = {.kp = 0.0525f,
                                  .ki = 0.0005f,
                                  .kd = 0.00000f,
                                  .output_limit = 10.0f,
                                  .integral_limit = 10.0f};
  M3508_PID_Params_t pos_pid = {.kp = 1.8f,
                                .ki = 0.0f,
                                .kd = 0.06f,
                                .output_limit = 5000.0f,
                                .integral_limit = 60.0f};
  M3508_SetPIDParams(&motor1, &speed_pid, &pos_pid);
  //
  M3508_SetMode(&motor1, M3508_MODE_CURRENT);
  /*

  */
  BSP_Flash_Init();
  BSP_Flash_Read(FLASH_USER_START_ADDR, flash_test_data,
                 sizeof(flash_test_data));
  // 初始化 LED 硬件
  BSP_BreathLED_Init();
  BSP_BreathLED_InitConfig();
  // 按键初始化
  Key_Logic_Init();
  //
  HAL_TIM_Base_Start_IT(&htim3);
  HAL_TIM_Base_Start_IT(&htim6);
}

/*
  应用主循环函数
*/
void App_Main_Loop(void) {
  //
  if (flash_write) {
    float flash_write_data[10] = {111.0f, 114.0f, 541.0f};
    Flash_Status status;

    // FIX: 在写入之前，必须先擦除 Flash 页面
    // 擦除从 FLASH_USER_START_ADDR 开始的页面
    BSP_Flash_ErasePage(FLASH_USER_START_PAGE);

    status = BSP_Flash_Write(FLASH_USER_START_ADDR, flash_write_data,
                             sizeof(flash_write_data));

    // 这里可以添加打印或 LED 指示来检查写入状态 (status)
    // if (status != FLASH_OK) { /* 写入失败处理 */ }

    flash_write = 0;
  }
  if (flash_read) {
    BSP_Flash_Read(FLASH_USER_START_ADDR, flash_test_data,
                   sizeof(flash_test_data));
    flash_read = 0;
  }
}
/**
 * @brief  定时器中断回调函数
 * @retval  灯光状态机更新
 * @retval  电机控制周期
 * @retval
 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {

  if (htim->Instance == TIM1) {
    // TIM1 中断（1ms周期）用于更新LED状态机
    BSP_LED_Update();
  } else if (htim->Instance == TIM3) {
    KTH7823_ReadAngle(&henc1, &encoder_angle_deg);
    //
    M3508_SetTarget(&motor1, motor_target);
    M3508_PIDCalculate();
    M3508_SendAll();
  } else if (htim->Instance == TIM6) {
    Key_Logic_Task();
  }
}