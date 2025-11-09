#include "bsp_led.h"
#include "main.h" // 包含 HAL_GetTick()

// LED 配置结构体，包含独立状态
typedef struct {
  LED_MODE mode;
  uint32_t channel;
  // TIM 通道 (e.g., TIM_CHANNEL_1, TIM_CHANNEL_4)
  uint32_t last_tick;
  // 记录上一次状态切换时间
  uint16_t breath_brightness; // 呼吸灯亮度（0~ARR）
  int8_t breath_dir; // 呼吸灯亮度变化方向（1：递增，-1：递减）
  uint8_t max_duty_cycle; // 最大占空比百分比（0~100）

  // --- 新增变量用于 LED_PULSE 和 LED_COUNTED_FLASH ---
  uint32_t pulse_duration; // LED_PULSE 模式下亮持续时间
  uint16_t cycle_counter;  // LED_COUNTED_FLASH 模式下当前循环的计数
  uint16_t cycle_state_ms; // LED_COUNTED_FLASH 模式下当前状态持续时间
  LED_CountedFlash_Config_t flash_cfg; // LED_COUNTED_FLASH 的配置参数
                                       // --- 新增变量结束 ---
} LED_Config;

// 两个 LED 的配置数组
static LED_Config led_configs[LED_COUNT] = {
    // LED_YELLOW (TIM1 CH1)
    {.mode = LED_OFF,
     .channel = TIM_CHANNEL_1,
     .last_tick = 0,
     .breath_brightness = 0,
     .breath_dir = 1,
     .max_duty_cycle = 100,
     .pulse_duration = 100, // 默认 100ms 脉冲
     .cycle_counter = 0,
     .cycle_state_ms = 0},
    // LED_GREEN (TIM1 CH4)
    {.mode = LED_OFF,
     .channel = TIM_CHANNEL_4,
     .last_tick = 0,
     .breath_brightness = 0,
     .breath_dir = 1,
     .max_duty_cycle = 100,
     .pulse_duration = 100, // 默认 100ms 脉冲
     .cycle_counter = 0,
     .cycle_state_ms = 0}};

/**
 * @brief 设置指定 LED 的最大亮度
 * (保持不变)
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
  uint32_t max_compare = (uint32_t)arr * config->max_duty_cycle / 100;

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
 * @brief 新增：配置并启动指定次数的周期性闪烁
 * @param led_id 要控制的 LED
 * @param config 闪烁的配置参数
 */
void BSP_LED_SetCountedFlash(LED_ID led_id,
                             const LED_CountedFlash_Config_t *config) {
  if (led_id >= LED_COUNT)
    return;

  LED_Config *led_config = &led_configs[led_id];

  // 复制配置
  led_config->flash_cfg = *config;

  // 启动模式
  BSP_LED_Status(led_id, LED_COUNTED_FLASH);
}

/**
 * @brief 初始化 LED 相关硬件（TIM1 CH1/CH4 PWM）
 * (保持不变)
 */
void BSP_BreathLED_Init(void) {
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_4);

  // 初始关闭所有 LED
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 0);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4, 0);

  // 启动 TIM1 中断（用于呼吸灯和闪烁的定时更新）
  HAL_TIM_Base_Start_IT(&htim1);
}

/**
 * @brief 初始化 LED 配置
 * (保持不变)
 */
void BSP_BreathLED_InitConfig(void) {
  BSP_LED_Status(LED_YELLOW, LED_OFF);
  BSP_LED_Status(LED_GREEN, LED_BREATH);
  BSP_LED_SetBrightnessLevel(LED_GREEN, 15);
  BSP_LED_SetBrightnessLevel(LED_YELLOW, 100);
}

/**
 * @brief 设置指定 LED 的工作模式
 */
void BSP_LED_Status(LED_ID led_id, LED_MODE mode) {
  if (led_id >= LED_COUNT)
    return; // ID 越界检查

  LED_Config *config = &led_configs[led_id];

  // 允许重复调用 LED_PULSE 来再次触发单次脉冲
  if (mode == config->mode && mode != LED_PULSE)
    return;

  config->mode = mode;
  uint16_t arr = htim1.Instance->ARR;

  // 根据最大占空比百分比计算出 CCR 值
  uint32_t max_compare = (uint32_t)arr * config->max_duty_cycle / 100;

  switch (mode) {
  case LED_OFF:
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0);
    break;

  case LED_ON:
    // 常亮亮度为 max_compare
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

  // --- 新增模式初始化 ---
  case LED_PULSE:
    // 立即点亮 LED，并准备在 BSP_LED_Update 中倒计时熄灭
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, (uint16_t)max_compare);
    config->last_tick = HAL_GetTick();
    // 脉冲模式无需额外的配置函数，持续时间默认为 100ms
    config->pulse_duration = 100;
    break;

  case LED_COUNTED_FLASH:
    // 初始化周期性闪烁状态
    __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0); // 从灭开始
    config->last_tick = HAL_GetTick();
    config->cycle_counter = 0;  // 重置计数
    config->cycle_state_ms = 0; // 重置当前状态计时
    break;
    // --- 新增模式初始化结束 ---

  default:
    break;
  }
}

/**
 * @brief 更新 LED 状态（需在 TIM1 中断中周期性调用）
 * @note 假设 TIM1 中断调用周期为 1ms
 */
void BSP_LED_Update(void) {
  uint32_t current_tick = HAL_GetTick(); // 获取系统运行时间（ms）
  uint16_t arr = htim1.Instance->ARR; // 获取 TIM1 的 ARR 值（PWM 周期）

  for (int i = 0; i < LED_COUNT; i++) {
    LED_Config *config = &led_configs[i]; // 当前 LED 的配置

    // 根据百分比计算出最大占空比的 CCR 值 (Compare Register Value)
    uint32_t max_compare = (uint32_t)arr * config->max_duty_cycle / 100;

    switch (config->mode) {
    case LED_BREATH: {
      // ... (LED_BREATH 逻辑保持不变) ...
      uint32_t breath_range = (max_compare == 0) ? arr : max_compare;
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
      // ... (LED_FLASH_FAST/SLOW 逻辑保持不变) ...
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

    // --- 新增模式更新逻辑 ---
    case LED_PULSE: {
      // 单次脉冲逻辑：亮 pulse_duration ms 后自动熄灭
      if (current_tick - config->last_tick >= config->pulse_duration) {
        BSP_LED_Status((LED_ID)i, LED_OFF); // 切换到 LED_OFF
      }
      break;
    }

    case LED_COUNTED_FLASH: {
      LED_CountedFlash_Config_t *cfg = &config->flash_cfg;

      if (current_tick - config->last_tick >= config->cycle_state_ms) {
        config->last_tick = current_tick;

        // 状态机：循环闪烁 N 次 (亮 -> 灭 -> 亮 -> ...) -> 周期等待 (灭)

        if (config->cycle_counter < cfg->flash_count) {
          // 处于闪烁阶段 (0到N-1次)
          uint16_t current_compare =
              __HAL_TIM_GET_COMPARE(&htim1, config->channel);

          if (current_compare > 0) {
            // 当前是亮态 -> 切换为灭态
            __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0);
            config->cycle_state_ms = cfg->flash_off_time; // 灭 T_off 时间
            config->cycle_counter++; // 计数在灭态结束后增加

          } else {
            // 当前是灭态 -> 切换为亮态
            __HAL_TIM_SET_COMPARE(&htim1, config->channel,
                                  (uint16_t)max_compare);
            config->cycle_state_ms = cfg->flash_on_time; // 亮 T_on 时间
          }
        } else {
          // 处于等待阶段 (计数完成，等待 T_wait 时间)
          __HAL_TIM_SET_COMPARE(&htim1, config->channel, 0); // 确保是灭态
          config->cycle_state_ms = cfg->cycle_off_time; // 灭 T_wait 时间

          // 等待结束，重置计数
          config->cycle_counter = 0;
          // 注意：如果需要只闪烁一次 N 次就停止，可以在这里切换到 LED_OFF
          // if (cfg->cycle_off_time == 0) BSP_LED_Status((LED_ID)i, LED_OFF);
        }
      }
      break;
    }
      // --- 新增模式更新逻辑结束 ---

    default:
      // LED_OFF / LED_ON 模式无需更新
      break;
    }
  }
}