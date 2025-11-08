#ifndef BSP_KEY_H
#define BSP_KEY_H

#include "main.h"
#include "stm32f1xx_hal.h"
#include <stdint.h>

// 按键引脚定义（与CubeMX配置一致）

// --- 枚举定义 ---

// 按键事件枚举
typedef enum {
  KEY_EVENT_NONE = 0,          // 无事件
  KEY_EVENT_CLICK,             // 单击事件（按下后快速松开）
  KEY_EVENT_LONG_PRESS,        // 长按事件（持续按下超过阈值）
  KEY_EVENT_LONG_PRESS_RELEASE // 长按松开事件
} Key_Event_t;

// 按键状态枚举（用于状态机）
typedef enum {
  KEY_STATE_IDLE = 0,        // 0: 空闲状态
  KEY_STATE_DEBOUNCE_PRESS,  // 1: 按下防抖中
  KEY_STATE_PRESSED,         // 2: 按下状态 (防抖成功)
  KEY_STATE_LONG_PRESSED,    // 3: 长按状态 (触发长按事件后)
  KEY_STATE_DEBOUNCE_RELEASE // 4: 松开发抖中
} Key_State_t;

// --- 结构体定义 ---

// 按键配置结构体（所有状态和计时信息）
typedef struct {
  uint16_t debounce_time;    // 防抖时间（单位：ms）
  uint16_t long_press_time;  // 长按判定阈值（单位：ms）
  Key_State_t current_state; // 当前状态
  uint32_t press_start_time; // 按下开始时间戳
  uint32_t last_event_time; // 上次电平变化时间（用于松开发抖计时）
} Key_Handle_t;

// --- 外部变量声明 ---

extern Key_Handle_t g_key; // 全局按键句柄

// --- 函数声明 ---

/**
 * @brief 按键GPIO和EXTI初始化
 */
void BSP_Key_Init(void);

/**
 * @brief 按键事件检测（需在定时中断中周期调用，运行状态机）
 * @param key 按键句柄
 * @return 按键事件（Key_Event_t）
 */
Key_Event_t BSP_Key_Process(Key_Handle_t *key);

/**
 * @brief 按键中断处理函数（在EXTI中断中调用，只做精简处理）
 * @param key 按键句柄
 */
void BSP_Key_IRQHandler(Key_Handle_t *key);

#endif // BSP_KEY_H