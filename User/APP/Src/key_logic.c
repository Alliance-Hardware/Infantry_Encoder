#include "key_logic.h"
#include "bsp_key.h"
#include "bsp_led.h"

// 外部声明全局按键句柄
extern Key_Handle_t g_key;

/**
 * @brief 应用层按键逻辑初始化函数（可选）
 */
void Key_Logic_Init(void) {
  // 如果 Key_Logic 有需要初始化的资源，可以在这里添加。
  BSP_Key_Init(); // 初始化按键硬件和句柄
}

/**
 * @brief 应用层按键任务函数：获取事件并执行对应操作
 * @note 必须在固定的周期（例如 10ms）中调用。
 */
void Key_Logic_Task(void) {
  // 1. 调用 BSP 驱动，运行状态机并获取按键事件
  Key_Event_t key_event = BSP_Key_Process(&g_key);

  // 2. 根据按键事件执行对应操作（业务逻辑）
  switch (key_event) {
  case KEY_EVENT_CLICK:
    // 单击事件：黄色 LED 常亮
    BSP_LED_Status(LED_YELLOW, LED_ON);
    BSP_LED_SetBrightnessLevel(LED_YELLOW, 100);
    break;

  case KEY_EVENT_LONG_PRESS:
    // 长按事件：黄色 LED 闪烁
    BSP_LED_Status(LED_YELLOW, LED_FLASH_FAST);
    BSP_LED_SetBrightnessLevel(LED_YELLOW, 50);
    break;

  case KEY_EVENT_LONG_PRESS_RELEASE:
    // 长按松开：关闭黄色 LED
    BSP_LED_Status(LED_YELLOW, LED_OFF);
    break;

  default:
    break;
  }
}