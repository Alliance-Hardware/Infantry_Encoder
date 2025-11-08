#ifndef KEY_LOGIC_H
#define KEY_LOGIC_H

#include "main.h"

/**
 * @brief 应用层按键逻辑初始化函数（可选，用于初始化相关依赖）
 */
void Key_Logic_Init(void);

/**
 * @brief 应用层按键任务函数
 * @note 必须在定时器中断（如 TIM6）中周期性调用。
 * 该函数内部会调用 BSP_Key_Process 并处理所有事件。
 */
void Key_Logic_Task(void);

#endif // KEY_LOGIC_H