#ifndef BSP_LED_H
#define BSP_LED_H

#include "stm32f1xx_hal.h"

// 外部声明 TIM1 句柄（由 CubeMX 生成）
extern TIM_HandleTypeDef htim1;

// LED 标识符枚举
typedef enum {
  LED_YELLOW = 0, // 黄色 LED (TIM1 CH1)
  LED_GREEN,      // 绿色 LED (TIM1 CH4)
  LED_COUNT       // LED 数量，用于数组大小
} LED_ID;

// LED 模式枚举
typedef enum {
  LED_OFF,        // 关闭
  LED_ON,         // 常亮
  LED_BREATH,     // 呼吸模式
  LED_FLASH_FAST, // 快闪（500ms 周期）
  LED_FLASH_SLOW  // 慢闪（1000ms 周期）
} LED_MODE;

// 呼吸灯参数（可根据需求调整）
#define BREATH_PERIOD_MS 1000 // 单次亮度渐变周期（总呼吸周期 2 秒）
#define BREATH_STEP 1         // 亮度步进值
#define FLASH_FAST_PERIOD 500  // 快闪周期（500ms）
#define FLASH_SLOW_PERIOD 1000 // 慢闪周期（1000ms）

// 初始化函数
void BSP_BreathLED_Init(void);
void BSP_BreathLED_InitConfig(void);
// 设置指定 LED 的模式
void BSP_LED_Status(LED_ID led_id, LED_MODE mode);

// 新增功能: 设置指定 LED 的最大亮度（影响常亮、呼吸和闪烁的峰值亮度）
// duty_cycle_percent: 0~100，表示 0% 到 100% 的占空比
void BSP_LED_SetBrightnessLevel(LED_ID led_id, uint8_t duty_cycle_percent);

// 定时器中断中调用的更新函数（需在 TIM1 中断中调用）
void BSP_LED_Update(void);

#endif