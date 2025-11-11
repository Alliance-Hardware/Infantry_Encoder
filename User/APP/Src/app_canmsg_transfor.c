// C 标准库和硬件抽象层 (HAL) 头文件
#include "can.h"
#include "main.h" // 包含 Error_Handler 和系统级宏定义
#include "string.h"

// 应用程序模块头文件
#include "app_canmsg_transfor.h"
#include "app_flash.h"
#include "bsp_can.h"
#include "m3508_ctrl.h"

// 目标 M3508 电机控制 ID 定义
#define MAX_MOTOR_COUNT 8
#define TARGET_ID_1 0x200 // 对应于 CAN 报文 ID 0x200，通常用于控制电机 1-4
#define TARGET_ID_2 0x1FF // 对应于 CAN 报文 ID 0x1FF，通常用于控制电机 5-8

typedef struct {
  uint8_t motor_id; // 电机 ID (1 到 8)
  int16_t value;    // 16位控制值
} M3508_RxMsg_t;
/**
 * @brief 全局 M3508 电机接收消息数组。
 * 数组长度为 MAX_MOTOR_COUNT (8)。
 * 数组的索引 i 对应 Motor ID i+1 的数据。
 */
M3508_RxMsg_t g_m3508_rxmsg_buffer[MAX_MOTOR_COUNT];
// --- 初始化函数 ---

/**
 * @brief 初始化全局电机消息缓冲区。
 */
void RMCS_RxMsgBuffer_Init(void) {
  for (uint8_t i = 0; i < MAX_MOTOR_COUNT; i++) {
    g_m3508_rxmsg_buffer[i].motor_id = i + 1; // ID 从 1 开始
    g_m3508_rxmsg_buffer[i].value = 0;
  }
}
/**
 * @brief 处理从 CAN1 接收到的数据，并决定是否将其作为 M3508 控制命令转发到
 * CAN2。
 * @note 只有当接收到的 CAN ID (stdId) 与存储在 g_flash_data.led_flash_count
 * 中的 当前活动控制 ID (TARGET_ID_1 或 TARGET_ID_2)
 * 匹配时，消息才会被转发， 以实现控制命令的动态切换功能。
 */
void CAN1_RxData_Handler(uint16_t stdId, const uint8_t rx_data[8]) {
  if (stdId != TARGET_ID_1 && stdId != TARGET_ID_2) {
    return;
  }
  uint8_t start_motor_id; // 当前 CAN 帧中包含的第一个电机 ID

  // 1. 确定起始电机 ID
  if (stdId == TARGET_ID_1) { // 0x200
    // 0x200 包含 Motor ID 1, 2, 3, 4
    start_motor_id = 1;
  } else if (stdId == TARGET_ID_2) { // 0x1FF
    // 0x1FF 包含 Motor ID 5, 6, 7, 8
    start_motor_id = 5;
  } else {
    // 忽略非 M3508/M2006 反馈帧
    return;
  }
  // 2. 遍历 CAN 帧中包含的 4 组电机数据
  // i 是当前 CAN 帧内的电机序号 (0, 1, 2, 3)
  for (uint8_t i = 0; i < 4; i++) {

    // 2.1. 计算实际电机 ID
    uint8_t motor_id = start_motor_id + i;

    // 2.2. 计算全局数组索引 (数组索引 = ID - 1)
    uint8_t array_index = motor_id - 1;

    // 2.3. 确保索引在有效范围内 (虽然理论上不会越界)
    if (array_index >= MAX_MOTOR_COUNT) {
      continue;
    }

    // 2.4. 计算数据在 8 字节 CAN 帧中的起始偏移量
    // 你的要求是：
    // 0~1 字节对应 ID i (即 i=0 对应 start_motor_id)
    // 2~3 字节对应 ID i+1
    // 4~5 字节对应 ID i+2
    // 6~7 字节对应 ID i+3
    uint8_t data_offset = i * 2;

    // 2.5. 提取 16 位反馈值 (假设为大端模式: 高字节在前，低字节在后)
    // 提取 rx_data[data_offset] 和 rx_data[data_offset + 1]
    int16_t value =
        (int16_t)((rx_data[data_offset] << 8) | rx_data[data_offset + 1]);

    // 2.6. 更新全局数组中的数据
    g_m3508_rxmsg_buffer[array_index].value = value;
  }
}