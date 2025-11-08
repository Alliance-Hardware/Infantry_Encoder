#include "bsp_key.h"
#include "main.h" // 包含 HAL_GetTick() 和 GPIO 宏

// 全局按键句柄
Key_Handle_t g_key;

/**
 * @brief 按键GPIO和EXTI初始化
 */
void BSP_Key_Init(void) {
  // 初始化按键句柄参数
  g_key.debounce_time = 20;     // 20ms防抖
  g_key.long_press_time = 1000; // 1秒长按判定
  g_key.current_state = KEY_STATE_IDLE;
  g_key.press_start_time = 0;
  g_key.last_event_time = 0;

  // CubeMX 配置的 GPIO 和 EXTI 初始化应该在 main.c 中完成
  // 此处仅初始化软件句柄

  // 提示：若使用下拉输入，按键按下时电平为 GPIO_PIN_SET (高电平)
  // 首次读取电平以校准初始状态 (可选)
}

/**
 * @brief 按键中断处理函数（在EXTI中断中调用）
 * @param key 按键句柄
 */
void BSP_Key_IRQHandler(Key_Handle_t *key) {
  // 仅在中断触发时记录时间，防止在极短时间内的多次中断（硬件级去抖）
  // 实际的软件消抖和状态机逻辑在 BSP_Key_Process 中处理。

  // 如果您需要更快的响应，可以在这里设置一个标志，提示主循环/定时器立即处理。
  // 在本例中，我们依赖于定时器的固定周期调用。

  // 注意：清除中断标志的工作由 stm32f1xx_it.c 中的 HAL_GPIO_EXTI_IRQHandler
  // 完成 或者如果你选择不调用
  // HAL_GPIO_EXTI_IRQHandler，则必须在此处手动清除标志。
}

/**
 * @brief 按键事件检测（周期性采样，运行状态机）
 * @param key 按键句柄
 * @return 按键事件（Key_Event_t）
 * @note 必须在固定的周期（例如 TIM6 中断，10ms）中调用
 */
Key_Event_t BSP_Key_Process(Key_Handle_t *key) {
  if (key == NULL)
    return KEY_EVENT_NONE;

  uint32_t current_time = HAL_GetTick();
  // 假设使用下拉输入，按下时为高电平 (GPIO_PIN_SET)
  uint8_t current_level = HAL_GPIO_ReadPin(KEY_GPIO_Port, KEY_Pin);
  Key_Event_t temp_event = KEY_EVENT_NONE;

  // --- 状态机 ---
  switch (key->current_state) {

  case KEY_STATE_IDLE:
    if (current_level == GPIO_PIN_SET) { // 检测到按下
      key->press_start_time = current_time;
      key->current_state = KEY_STATE_DEBOUNCE_PRESS; // 进入按下防抖
    }
    break;

  case KEY_STATE_DEBOUNCE_PRESS:
    if (current_level == GPIO_PIN_RESET) {
      // 抖动，回到空闲
      key->current_state = KEY_STATE_IDLE;
    } else if (current_time - key->press_start_time >= key->debounce_time) {
      // 防抖成功，进入按下状态
      key->current_state = KEY_STATE_PRESSED;
    }
    break;

  case KEY_STATE_PRESSED:
  case KEY_STATE_LONG_PRESSED:
    if (current_level == GPIO_PIN_RESET) {             // 检测到松开
      key->last_event_time = current_time;             // 记录松开时间
      key->current_state = KEY_STATE_DEBOUNCE_RELEASE; // 进入松开发抖
    } else if (key->current_state == KEY_STATE_PRESSED) {
      // 长按检测（仅在 KEY_STATE_PRESSED 状态下检测）
      if (current_time - key->press_start_time >= key->long_press_time) {
        key->current_state = KEY_STATE_LONG_PRESSED;
        temp_event = KEY_EVENT_LONG_PRESS; // 触发长按事件
      }
    }
    break;

  case KEY_STATE_DEBOUNCE_RELEASE:
    if (current_level == GPIO_PIN_SET) {
      // 抖动，回到按下状态
      key->current_state = KEY_STATE_PRESSED;
    } else if (current_time - key->last_event_time >= key->debounce_time) {
      // 防抖成功，判定最终事件
      if (key->last_event_time - key->press_start_time < key->long_press_time) {
        // 总按下时间小于长按阈值 -> 单击
        temp_event = KEY_EVENT_CLICK;
      } else {
        // 总按下时间大于等于长按阈值 -> 长按松开
        temp_event = KEY_EVENT_LONG_PRESS_RELEASE;
      }

      // 恢复空闲状态
      key->current_state = KEY_STATE_IDLE;
    }
    break;
  }

  return temp_event;
}