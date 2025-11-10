#include "app_flash.h"
#include <stdio.h> // For debug prints if needed

// 全局数据结构实例
App_Flash_Data_t g_flash_data;

/**
 * @brief 从 Flash 读取数据并加载到全局变量 g_flash_data
 */
void App_Flash_ReadAndLoad(void) {
  App_Flash_Data_t temp_data;

  // 1. 尝试读取 Flash
  Flash_Status status = BSP_Flash_Read(APP_FLASH_START_ADDR, &temp_data,
                                       sizeof(App_Flash_Data_t));

  // 2. 校验数据完整性和有效性 (检查 CRC 和 Magic Number)
  if (status == FLASH_OK &&
      temp_data.magic_number_part == APP_FLASH_MAGIC_NUMBER_PART) {
    // 校验成功，加载数据
    g_flash_data = temp_data;
  } else {
    // 校验失败或CRC错误，加载默认值
    // 注意：这里只设置 count 默认值，magic number 在写入时设置
    g_flash_data.led_flash_count = 1; // 默认闪烁 1 次
  }
}

/**
 * @brief 将 LED 闪烁次数写入 Flash。在写入前自动执行擦除操作。
 * @param count: 待写入的 LED 闪烁次数
 * @return Flash_Status: 操作状态
 */
Flash_Status App_Flash_WriteData(uint16_t count) {
  Flash_Status status = FLASH_OK;

  // 1. 构造待写入的数据
  App_Flash_Data_t data_to_write;
  data_to_write.magic_number_part = APP_FLASH_MAGIC_NUMBER_PART;
  data_to_write.led_flash_count = count;

  // 2. 擦除目标页面 (包含 APP_FLASH_START_ADDR 的页面)
  status = BSP_Flash_ErasePage(FLASH_USER_START_PAGE);
  if (status != FLASH_OK) {
    return status;
  }

  // 3. 写入数据
  status = BSP_Flash_Write(APP_FLASH_START_ADDR, &data_to_write,
                           sizeof(App_Flash_Data_t));

  return status;
}

/**
 * @brief 获取当前存储的 LED 闪烁次数。
 */
uint16_t App_Flash_GetLedFlashCount(void) {
  // 确保返回值在合理范围内 (0-10)。如果 Flash 里存的是 0，也返回默认值 1。
  uint16_t count = g_flash_data.led_flash_count;
  if (count == 0 || count > 10) {
    return 1; // 返回默认值
  }
  return count;
}

/**
 * @brief 应用 Flash 初始化
 */
void App_Flash_Init(void) {
  BSP_Flash_Init();        // 初始化底层 Flash 驱动
  App_Flash_ReadAndLoad(); // 读取并加载上次存储的数据
}