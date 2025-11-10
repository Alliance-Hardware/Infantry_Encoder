#include "key_logic.h"
#include "app_flash.h"
#include "bsp_key.h"
#include "bsp_led.h"
#include "m3508_ctrl.h"
#include "main.h" // 引入 HAL_GetTick()
// 点按计数模式下的超时时间（例如：2000ms内无点按则认为点按停止）
#define KEY_TAP_TIMEOUT_MS 2000
// 外部声明全局按键句柄
extern Key_Handle_t g_key;
//
extern M3508_Handle_t motor1;
// --- Key Logic 状态变量 ---
typedef enum {
  KEY_MODE_NORMAL = 0,  // 正常模式 (黄灯呼吸)
  KEY_MODE_TAP_COUNTING // 长按后进入的点按计数模式 (黄灯快闪)
} Key_AppMode_t;

static Key_AppMode_t g_app_mode = KEY_MODE_NORMAL;
static uint32_t g_tap_count = 0;     // 记录点按次数
static uint32_t g_last_tap_time = 0; // 记录上次点按的时间戳

/**
 * @brief 内部函数：结算点按次数并退出设置模式
 * @param event_triggered: 是否由按键事件触发
 * (在此简化逻辑中，此参数不再重要，但保留签名)
 */
static void Key_Logic_ExitCountingMode(uint8_t event_triggered) {
  if (g_app_mode != KEY_MODE_TAP_COUNTING) {
    return;
  }

  // --- 退出点按计数模式，记录最终结果 ---

  // 1. 启动绿灯周期性闪烁来反馈点按次数
  if (g_tap_count > 0) {
    // 配置闪烁：最多显示 8 次点按
    LED_CountedFlash_Config_t flash_cfg = {
        .flash_count = (g_tap_count > 8) ? 8 : (uint16_t)g_tap_count,
        .flash_on_time = 100,  // 亮 100ms
        .flash_off_time = 100, // 灭 100ms
        .cycle_off_time = 1500 // 每次闪烁循环后，熄灭 1.5 秒
    };
    // 绿灯按照设置模式中按键按下的次数周期性闪烁
    BSP_LED_SetCountedFlash(LED_GREEN, &flash_cfg);

  } else {
    // 如果没有点按次数，确保绿灯保持默认的 1s 闪烁状态
    // 重新初始化绿灯到默认模式
    LED_CountedFlash_Config_t default_flash_cfg = {
        .flash_count = 1,      // 只闪烁 1 次
        .flash_on_time = 100,  // 亮 100ms
        .flash_off_time = 100, // 灭 100ms
        .cycle_off_time = 1000 // 每次闪烁循环后，熄灭 1000ms
    };
    BSP_LED_SetCountedFlash(LED_GREEN, &default_flash_cfg);
  }

  // 2. 切换回正常模式
  g_app_mode = KEY_MODE_NORMAL;
  App_Flash_WriteData(g_tap_count);
  g_tap_count = 0; // 清零计数器
  App_Flash_ReadAndLoad();
  M3508_ChangeMotorId(&motor1, g_flash_data.led_flash_count);

  // 3. 黄灯回到常态（呼吸模式）
  BSP_LED_Status(LED_YELLOW, LED_BREATH);
}

/**
 * @brief 内部函数：处理点按计数模式的超时逻辑（唯一的退出路径）
 */
static void Key_Logic_CheckTimeout(void) {
  if (g_app_mode == KEY_MODE_TAP_COUNTING) {
    // 如果上次点按时间超过了超时阈值
    if (HAL_GetTick() - g_last_tap_time > KEY_TAP_TIMEOUT_MS) {
      // 超时触发结算，退出设置模式
      Key_Logic_ExitCountingMode(0);
    }
  }
}

/**
 * @brief 应用层按键逻辑初始化函数（可选）
 */
void Key_Logic_Init(void) {
  BSP_Key_Init(); // 初始化按键硬件和句柄
  g_app_mode = KEY_MODE_NORMAL;
  g_tap_count = 0;

  // 1. 设置黄灯初始为呼吸模式（常态指示）
  BSP_LED_Status(LED_YELLOW, LED_BREATH);
  BSP_LED_SetBrightnessLevel(LED_YELLOW, 100); // 呼吸峰值亮度
  App_Flash_GetLedFlashCount();
  // 2. 设置绿灯默认状态为 1s 闪烁（默认常态状态）
  LED_CountedFlash_Config_t default_flash_cfg = {
      .flash_count = g_flash_data.led_flash_count,
      .flash_on_time = 100,  // 亮 100ms
      .flash_off_time = 100, // 灭 100ms
      .cycle_off_time = 1000 // 每次闪烁循环后，熄灭 1000ms
  };
  BSP_LED_SetCountedFlash(LED_GREEN, &default_flash_cfg);
}

/**
 * @brief 应用层按键任务函数：获取事件并执行对应操作
 * @note 必须在固定的周期（例如 10ms）中调用。
 */
void Key_Logic_Task(void) {
  // 1. 运行状态机并获取按键事件
  Key_Event_t key_event = BSP_Key_Process(&g_key);

  // 2. 在处理事件前，先检查点按计数模式是否超时
  Key_Logic_CheckTimeout();

  // 3. 事件处理：根据当前模式处理事件
  switch (key_event) {
  case KEY_EVENT_CLICK:
    if (g_app_mode == KEY_MODE_NORMAL) {
      // 正常模式下的单击：瞬时反馈
      BSP_LED_Status(LED_GREEN, LED_PULSE);

    } else if (g_app_mode == KEY_MODE_TAP_COUNTING) {
      // 点按计数模式下的单击：增加计数器
      g_tap_count++;
      g_last_tap_time = HAL_GetTick(); // 重置计时器，防止超时退出

      // 视觉反馈：每次点按绿色 LED 单次闪烁 (使用 LED_PULSE)
      BSP_LED_Status(LED_GREEN, LED_PULSE);
      BSP_LED_SetBrightnessLevel(LED_GREEN, 100); // 确保脉冲亮度是满的
    }
    break;

  case KEY_EVENT_LONG_PRESS:
    if (g_app_mode == KEY_MODE_NORMAL) {
      // 正常模式下的长按：进入点按计数模式（设置模式）
      g_app_mode = KEY_MODE_TAP_COUNTING;
      g_tap_count = 0;
      g_last_tap_time = HAL_GetTick(); // 启动计时器

      // 停止绿灯默认闪烁，等待结果显示
      BSP_LED_Status(LED_GREEN, LED_OFF);

      // 视觉反馈：黄色 LED 进入快闪状态，提示已进入设置模式
      BSP_LED_Status(LED_YELLOW, LED_FLASH_FAST);
      BSP_LED_SetBrightnessLevel(LED_YELLOW, 100);
    }
    break;

  case KEY_EVENT_LONG_PRESS_RELEASE:
    // 根据新逻辑，长按松开不触发结算，仅等待超时退出。
    // 如果当前处于计数模式，忽略此事件，状态将保持不变。
    break;

  default:
    break;
  }
}