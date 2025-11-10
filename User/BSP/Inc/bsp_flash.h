#ifndef BSP_FLASH_H
#define BSP_FLASH_H

#include "stm32f1xx_hal.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// -------------------------- Flash 配置参数（STM32F105RBT6
// 专属）--------------------------
#ifndef FLASH_PAGE_SIZE
#define FLASH_PAGE_SIZE 1024U // STM32F105RBT6 单页大小：1KB（共128页，0~127）
#endif
#define FLASH_BASE_ADDR 0x08000000U // Flash 起始地址
#define FLASH_USER_START_PAGE                                                  \
  100U // 用户数据起始页（100页=100KB，避免覆盖程序）
#define FLASH_USER_END_PAGE                                                    \
  127U // 用户数据结束页（28页=28KB，可根据程序大小调整）

// 计算用户区地址范围
#define FLASH_USER_START_ADDR                                                  \
  (FLASH_BASE_ADDR + FLASH_USER_START_PAGE * FLASH_PAGE_SIZE)
#define FLASH_USER_END_ADDR                                                    \
  (FLASH_BASE_ADDR + (FLASH_USER_END_PAGE + 1) * FLASH_PAGE_SIZE - 1U)

// 数据校验方式：CRC8（与原逻辑一致）
typedef uint8_t flash_crc_t;

// 操作状态枚举（保留原逻辑）
typedef enum {
  FLASH_OK = 0x00,
  FLASH_ERR_ADDR = 0x01,  // 地址越界/对齐错误
  FLASH_ERR_LOCK = 0x02,  // 解锁失败
  FLASH_ERR_ERASE = 0x03, // 擦除失败
  FLASH_ERR_WRITE = 0x04, // 写入失败
  FLASH_ERR_CRC = 0x05    // 校验失败
} Flash_Status;

// -------------------------- 函数声明 --------------------------
/**
 * @brief 初始化Flash（F1无需配置等待周期，仅初始化校验）
 */
void BSP_Flash_Init(void);

/**
 * @brief 擦除指定页（必须是用户区内的页）
 * @param page_num：页号（FLASH_USER_START_PAGE ~ FLASH_USER_END_PAGE）
 * @return 操作状态
 */
Flash_Status BSP_Flash_ErasePage(uint32_t page_num);

/**
 * @brief 写入任意类型数据（带CRC8校验，适配F1 2字节对齐）
 * @param addr：写入地址（用户区内，必须2字节对齐）
 * @param data：数据指针
 * @param data_size：数据大小（字节）
 * @return 操作状态
 */
Flash_Status BSP_Flash_Write(uint32_t addr, const void *data,
                             uint16_t data_size);

/**
 * @brief 读取任意类型数据（带CRC8校验）
 * @param addr：读取地址（用户区内，必须2字节对齐）
 * @param data：接收数据的缓冲区
 * @param data_size：数据大小（字节）
 * @return 操作状态
 */
Flash_Status BSP_Flash_Read(uint32_t addr, void *data, uint16_t data_size);

/**
 * @brief 计算CRC8校验值（CRC8-ROHC，多项式0x31，与原逻辑一致）
 * @param data：数据指针
 * @param len：数据长度（字节）
 * @return CRC8结果
 */
flash_crc_t BSP_Flash_CalcCRC(const void *data, uint16_t len);

#endif