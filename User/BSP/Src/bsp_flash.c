#include "bsp_flash.h"

// 内部函数声明
static uint32_t _get_page_num(uint32_t addr);
static bool _is_addr_valid(uint32_t addr, uint16_t size);

/**
 * @brief 初始化Flash（STM32F1无需配置等待周期，仅清除错误标志）
 */
void BSP_Flash_Init(void) {
  // 修正：清除 FLASH_FLAG_EOP (End of Operation)
  // 是必须的，它指示前一个操作已完成
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);
}

/**
 * @brief 擦除指定页（适配STM32F1擦除接口）
 */
Flash_Status BSP_Flash_ErasePage(uint32_t page_num) {
  // 检查页号合法性
  if (page_num < FLASH_USER_START_PAGE || page_num > FLASH_USER_END_PAGE) {
    return FLASH_ERR_ADDR;
  }

  FLASH_EraseInitTypeDef erase_init = {0};
  uint32_t page_error = 0;
  Flash_Status status = FLASH_OK;

  // 解锁Flash（F1解锁接口与G4一致）
  if (HAL_FLASH_Unlock() != HAL_OK) {
    return FLASH_ERR_LOCK;
  }

  // 修正：清除 FLASH_FLAG_EOP
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);

  // 配置擦除参数（F1无Bank，TypeErase保持一致）
  erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
  erase_init.PageAddress =
      FLASH_BASE_ADDR + page_num * FLASH_PAGE_SIZE; // F1需指定页起始地址
  erase_init.NbPages = 1;

  // 执行擦除（F1使用HAL_FLASHEx_Erase，参数与G4兼容）
  if (HAL_FLASHEx_Erase(&erase_init, &page_error) != HAL_OK) {
    status = FLASH_ERR_ERASE;
  }

  // 锁定Flash
  HAL_FLASH_Lock();
  return status;
}

/**
 * @brief 写入任意类型数据（适配F1 2字节对齐+半字编程）
 */
Flash_Status BSP_Flash_Write(uint32_t addr, const void *data,
                             uint16_t data_size) {
  // 检查地址合法性、缓冲区有效性
  if (!_is_addr_valid(addr, data_size) || data == NULL || data_size == 0) {
    return FLASH_ERR_ADDR;
  }

  // STM32F1 编程要求 2字节对齐（核心差异）
  if ((addr & 0x01) != 0) {
    return FLASH_ERR_ADDR;
  }

  // 解锁Flash
  if (HAL_FLASH_Unlock() != HAL_OK) {
    return FLASH_ERR_LOCK;
  }

  // 修正：清除 FLASH_FLAG_EOP
  __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);

  uint32_t write_addr = addr;
  const uint8_t *data_ptr = (const uint8_t *)data;
  Flash_Status status = FLASH_OK;

  // 原逻辑：4字节数据+1字节CRC+3字节保留 → 共8字节/块（适配F1 2字节编程）
  while (data_size > 0) {
    uint8_t block_size = (data_size >= 4) ? 4 : data_size;
    uint64_t double_word = 0; // 仍用8字节存储（兼容原数据结构）

    // 1. 构造8字节数据块（4字节数据+1字节CRC+3字节保留）
    memcpy(&double_word, data_ptr, block_size);
    ((uint8_t *)&double_word)[4] =
        BSP_Flash_CalcCRC(data_ptr, block_size); // CRC8存在第5字节

    // 2. 按F1半字（2字节）编程（核心差异：G4是双字，F1是半字）
    for (uint8_t i = 0; i < 8; i += 2) { // 每次写2字节
      uint16_t half_word = *((uint16_t *)((uint8_t *)&double_word + i));
      if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, write_addr + i,
                            half_word) != HAL_OK) {
        status = FLASH_ERR_WRITE;
        goto exit_write; // 写入失败，退出循环
      }
    }

    // 3. 更新指针
    data_ptr += block_size;
    data_size -= block_size;
    write_addr += 8; // 每块占用8字节Flash（与原逻辑一致）
  }

exit_write:
  HAL_FLASH_Lock();
  return status;
}

/**
 * @brief 读取任意类型数据（与原逻辑一致，适配F1地址）
 */
Flash_Status BSP_Flash_Read(uint32_t addr, void *data, uint16_t data_size) {
  // 检查地址合法性和缓冲区有效性
  if (!_is_addr_valid(addr, data_size) || data == NULL || data_size == 0) {
    return FLASH_ERR_ADDR;
  }

  // 2字节对齐检查（与写入一致）
  if ((addr & 0x01) != 0) {
    return FLASH_ERR_ADDR;
  }

  uint32_t read_addr = addr;
  uint8_t *data_ptr = (uint8_t *)data;

  while (data_size > 0) {
    uint8_t block_size = (data_size >= 4) ? 4 : data_size;

    // 读取8字节块（4字节数据+1字节CRC+3字节保留）
    uint32_t stored_data = *(volatile uint32_t *)(read_addr); // 前4字节数据
    // 注意：这里读取第5字节作为CRC，需要确保指针正确访问内存
    uint8_t stored_crc = *(volatile uint8_t *)(read_addr + 4); // 第5字节CRC

    // 拆解数据字节（小端模式，与原逻辑一致）
    uint8_t data_bytes[4];
    data_bytes[0] = (uint8_t)(stored_data >> 0);
    data_bytes[1] = (uint8_t)(stored_data >> 8);
    data_bytes[2] = (uint8_t)(stored_data >> 16);
    data_bytes[3] = (uint8_t)(stored_data >> 24);

    // CRC校验（与原逻辑一致）
    flash_crc_t calc_crc = BSP_Flash_CalcCRC(data_bytes, block_size);
    if (calc_crc != stored_crc) {
      return FLASH_ERR_CRC;
    }

    // 复制有效数据到缓冲区
    memcpy(data_ptr, data_bytes, block_size);

    // 更新指针
    data_ptr += block_size;
    data_size -= block_size;
    read_addr += 8; // 每块8字节（与原逻辑一致）
  }

  return FLASH_OK;
}

/**
 * @brief 计算CRC8校验值（保留原逻辑，无修改）
 */
flash_crc_t BSP_Flash_CalcCRC(const void *data, uint16_t len) {
  const uint8_t *ptr = (const uint8_t *)data;
  uint8_t crc = 0xFF; // 初始值

  while (len--) {
    crc ^= *ptr++;
    for (uint8_t i = 0; i < 8; i++) {
      if (crc & 0x80) {
        crc = (crc << 1) ^ 0x31; // 多项式0x31（CRC8-ROHC）
      } else {
        crc <<= 1;
      }
    }
  }
  return crc;
}

// 内部函数：获取地址对应的页号（适配F1页大小）
static uint32_t _get_page_num(uint32_t addr) {
  return (addr - FLASH_BASE_ADDR) / FLASH_PAGE_SIZE;
}

// 内部函数：检查地址是否在用户区内且不越界（保留原逻辑，适配F1页大小）
static bool _is_addr_valid(uint32_t addr, uint16_t size) {
  if (size == 0)
    return false;

  // 每4字节数据占用8字节Flash（与原逻辑一致）
  uint32_t num_blocks = (size + 3) / 4; // 向上取整到4字节
  uint32_t required_size = num_blocks * 8;
  uint32_t end_addr = addr + required_size - 1;

  // 检查地址范围
  if (addr < FLASH_USER_START_ADDR || end_addr > FLASH_USER_END_ADDR) {
    return false;
  }

  // 检查页范围
  uint32_t page_start = _get_page_num(addr);
  uint32_t page_end = _get_page_num(end_addr);
  return (page_start >= FLASH_USER_START_PAGE &&
          page_end <= FLASH_USER_END_PAGE);
}