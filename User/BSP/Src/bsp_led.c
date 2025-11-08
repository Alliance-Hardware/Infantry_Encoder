#include "bsp_led.h"

// LED 配置结构体，包含独立状态
typedef struct {
  LED_MODE mode;
  uint32_t channel;           // TIM 通道 (e.g., TIM_CHANNEL_1, TIM_CHANNEL_4)
  uint32_t last_tick;         // 记录上一次状态切换时间
  uint16_t breath_brightness; // 呼吸灯亮度（0~ARR）
  int8_t breath_dir; // 呼吸灯亮度变化方向（1：递增，-1：递减）
  uint8_t max_duty_cycle; // 修改：最大占空比百分比（0~100）
} LED_Config;

// 两个 LED 的配置数组
static LED_Config led_configs[LED_COUNT] = {
    // LED_YELLOW (TIM1 CH1)
    {
        .mode = LED_OFF,
        .channel = TIM_CHANNEL_1,
        .last_tick = 0,
        .breath_brightness = 0,
        .breath_dir = 1,
        .max_duty_cycle = 100 // 默认 100%
    },
    // LED_GREEN (TIM1 CH4)
    {
        .mode = LED_OFF,
        .channel = TIM_CHANNEL_4,
        .last_tick = 0,
        .breath_brightness = 0,
        .breath_dir = 1,
        .max_duty_cycle = 100 // 默认 100%
    }};

/**
 * @brief 设置指定 LED 的最大亮度
 * @param led_id: 目标 LED (LED_YELLOW/LED_GREEN)
 * @param duty_cycle_percent: 0~100，表示 0% 到 100% 的占空比
 */
void BSP_LED_SetBrightnessLevel(LED_ID led_id, uint8_t duty_cycle_percent) {
  if (led_id >= LED_COUNT)
    return;

  // 限制在 0% 到 100% 之间
  if (duty_cycle_percent > 100) {
    duty_cycle_percent = 100;
  }

  led_configs[led_id].max_duty_cycle = duty_cycle_percent;

  // 如果当前处于常亮或闪烁亮态，立即更新亮度
  LED_Config *config = &led_configs[led_id];
  uint16_t arr = htim1.Instance->ARR;

  // 计算新的最大 COMP_Value (占空比)
  uint32_t max_compare =
      (uint32_t)arr * config->max_duty_cycle / 100; // <-- 修改除数为 100

  if (config->mode == LED_ON) {
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, (uint16_t)max_compare);
  }
  // 对于闪烁模式，如果当前是亮态，也立即更新
  else if (config->mode == LED_FLASH_FAST || config->mode == LED_FLASH_SLOW) {
    uint16_t current_compare = __HAL_TIM_GET_COMPARE(&htim1, config->channel);
    if (current_compare > 0) {
      __HAL_TIM_SET_COMPARE(&htim1, config->channel, (uint16_t)max_compare);
    }
  }
}

/**
 * @brief 初始化 LED 相关硬件（TIM1 CH1/CH4 PWM）
 */
void BSP_BreathLED_Init(void) {
  // 启动 TIM1 计数器和 PWM 输出（CH1 - 黄色 LED）
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  // 启动 TIM1 计数器和 PWM 输出（CH4 - 绿色 LED）
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);

  // 初始关闭所有 LED
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, 0);

  // 启动 TIM1 中断（用于呼吸灯和闪烁的定时更新）
  HAL_TIM_Base_Start_IT(&htim1);
}

/**
 * @brief 更新 LED 状态（需在 TIM1 中断中周期性调用）
 * @note 建议定时器中断周期为 10ms
 */
void BSP_LED_Update(void) {
  uint32_t current_tick = HAL_GetTick(); // 获取系统运行时间（ms）
  uint16_t arr = htim1.Instance->ARR; // 获取 TIM1 的 ARR 值（PWM 周期）

  for (int i = 0; i < LED_COUNT; i++) {
    LED_Config *config = &led_configs[i]; // 当前 LED 的配置

    // 根据百分比计算出最大占空比的 CCR 值 (Compare Register Value)
    uint32_t max_compare =
        (uint32_t)arr * config->max_duty_cycle / 100; // <-- 修改除数为 100

    switch (config->mode) {
    case LED_BREATH: {
      // 呼吸灯逻辑：按固定周期渐变亮度

      // 关键修改: 呼吸的最大值是 max_compare
      uint32_t breath_range = (max_compare == 0) ? arr : max_compare;
      // 防止 breath_range / BREATH_STEP 结果为 0
      uint32_t steps = breath_range / BREATH_STEP;
      uint32_t breath_interval = BREATH_PERIOD_MS / (steps ? steps : 1);

      if (current_tick - config->last_tick >= breath_interval) {
        config->last_tick = current_tick;

        // 更新亮度（限制在 0~max_compare 范围内）
        config->breath_brightness += config->breath_dir * BREATH_STEP;

        if (config->breath_brightness >= max_compare) {
          config->breath_brightness = (uint16_t)max_compare;
          config->breath_dir = -1; // 达到最大亮度，开始递减
        } else if (config->breath_brightness <= 0) {
          config->breath_brightness = 0;
          config->breath_dir = 1; // 达到最小亮度，开始递增
        }

        // 设置 PWM 占空比（亮度）
        __HAL_TIM_SET_COMPARE(&htim1, config->channel,
                              config->breath_brightness);
      }
      break;
    }

    case LED_FLASH_FAST:
    case LED_FLASH_SLOW: {
      uint32_t flash_period = (config->mode == LED_FLASH_FAST)
                                  ? FLASH_FAST_PERIOD
                                  : FLASH_SLOW_PERIOD;

      // 闪烁逻辑：周期的一半时间间隔切换状态（亮/灭）
      if (current_tick - config->last_tick >= flash_period / 2) {
        config->last_tick = current_tick;

        // 关键修改: 亮态的占空比是 max_compare
        uint16_t current_compare =
            __HAL_TIM_GET_COMPARE(&htim1, config->channel);
        __HAL_TIM_SET_COMPARE(&htim1, config->channel,
                              (current_compare == 0) ? (uint16_t)max_compare
                                                     : 0);
      }
      break;
    }

    default:
      // LED_OFF / LED_ON 模式无需更新
      break;
    }
  }
}

/**
 * @brief 设置指定 LED 的工作模式
 * @param led_id: 目标 LED (LED_YELLOW/LED_GREEN)
 * @param mode: 目标模式
 */
void BSP_LED_Status(LED_ID led_id, LED_MODE mode) {
  if (led_id >= LED_COUNT)
    return; // ID 越界检查

  LED_Config *config = &led_configs[led_id];

  if (mode == config->mode)
    return; // 模式未变化，无需处理

  config->mode = mode;
  uint16_t arr = htim1.Instance->ARR; // 获取 PWM 周期值

  // 根据最大占空比百分比计算出 CCR 值
  uint32_t max_compare =
      (uint32_t)arr * config->max_duty_cycle / 100; // <-- 修改除数为 100

  switch (mode) {
  case LED_OFF:
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0);
    break;

  case LED_ON:
    // 关键修改: 常亮亮度为 max_compare
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, (uint16_t)max_compare);
    break;

  case LED_BREATH:
    // 初始化呼吸灯参数
    config->breath_brightness = 0;
    config->breath_dir = 1;
    config->last_tick = HAL_GetTick();
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0); // 立即设置为灭
    break;

  case LED_FLASH_FAST:
  case LED_FLASH_SLOW:
    // 初始化闪烁状态（从灭开始）
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0);
    config->last_tick = HAL_GetTick();
    break;

  default:
    break;
  }
}

void BSP_BreathLED_InitConfig(void) {
  // 初始化 LED 配置
  // 独立设置 LED 模式
  BSP_LED_Status(LED_YELLOW, LED_FLASH_SLOW); // 黄色 LED 呼吸
  BSP_LED_Status(LED_GREEN, LED_BREATH);      // 绿色 LED 慢闪
  BSP_LED_SetBrightnessLevel(LED_GREEN, 15);
  BSP_LED_SetBrightnessLevel(LED_YELLOW, 100);
}