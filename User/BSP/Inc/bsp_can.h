#ifndef BSP_CAN_H
#define BSP_CAN_H

#include "can.h" // STM32F105 使用 can.h
#include "main.h"

// 外部声明 CubeMX 生成的 CAN 句柄
extern CAN_HandleTypeDef hcan1;
extern CAN_HandleTypeDef hcan2;

// 标准 CAN 的 Tx/Rx Header 结构体
// F1系列 CAN 外设的数据帧长度固定为 8 字节，无需在结构体中存储 Data 数组

typedef struct {
  CAN_HandleTypeDef *hcan;
  CAN_TxHeaderTypeDef Header;
  // 实际数据在发送函数中作为参数传入
} CAN_TxFrame_TypeDef;

typedef struct {
  CAN_HandleTypeDef *hcan;
  CAN_RxHeaderTypeDef Header;
  uint8_t Data[8]; // 接收时用于存储数据
} CAN_RxFrame_TypeDef;

// 外部声明 CAN1 和 CAN2 的 Tx/Rx 结构体
extern CAN_TxFrame_TypeDef Can1TxFrame;
extern CAN_RxFrame_TypeDef Can1RxFrame;

extern CAN_TxFrame_TypeDef Can2TxFrame;
extern CAN_RxFrame_TypeDef Can2RxFrame;

// 外部函数声明
extern void BSP_CAN_Init(void);
extern void BSP_CAN_SendMsg(CAN_HandleTypeDef *hcan, uint16_t id,
                            uint8_t *tx_data);
// 终端电阻控制函数已移除

#endif /* __BSP_CAN_H__ */