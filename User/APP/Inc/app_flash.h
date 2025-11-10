#ifndef APP_FLASH_H
#define APP_FLASH_H

#include "bsp_flash.h"
#include <stdbool.h>
#include <stdint.h>

// 定义存储数据的结构体 (总大小 4 字节，对应 Flash 中的一个数据块 8 字节)
typedef struct {
  uint16_t magic_number_part; // 2 字节：用于校验，例如 0xFEED
  uint16_t led_flash_count;   // 2 字节：绿色 LED 闪烁次数 (0-10)
} App_Flash_Data_t;

// 定义 Flash 地址和魔法数字
#define APP_FLASH_START_ADDR FLASH_USER_START_ADDR
#define APP_FLASH_MAGIC_NUMBER_PART 0xFEED // 魔法数字前半部分

// 全局数据结构
extern App_Flash_Data_t g_flash_data;

// -------------------------- 函数声明 --------------------------

/**
 * @brief 应用 Flash 初始化。包含底层初始化和首次数据读取。
 */
void App_Flash_Init(void);

/**
 * @brief 从 Flash 读取数据并加载到全局变量 g_flash_data
 *
 */
void App_Flash_ReadAndLoad(void);

/**
 * @brief 将 LED 闪烁次数写入 Flash。
 * 函数内部会自动构造数据、擦除页面并执行写入。
 * @param count: 待写入的 LED 闪烁次数
 * @return Flash_Status: 操作状态
 */
Flash_Status App_Flash_WriteData(uint16_t count);

/**
 * @brief 获取当前存储的 LED 闪烁次数。
 * @return uint16_t: 存储的值 (如果无效则返回默认值 1)。
 */
uint16_t App_Flash_GetLedFlashCount(void);

#endif // APP_FLASH_H