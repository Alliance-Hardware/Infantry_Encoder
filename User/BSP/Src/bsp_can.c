// HAL & C
#include "app_flash.h"
#include "can.h" // 替换 fdcan.h
#include "main.h"
#include "string.h"
// USER
#include "bsp_can.h"
#include "float_converter.h"
#include "kth7823.h"
#include "m3508_ctrl.h"

// 目标 ID
#define TARGET_ID_1 0x1FF // 511
#define TARGET_ID_2 0x200 // 512
//
extern float encoder_angle_deg;
//
CAN_RxHeaderTypeDef can1_rx_header;
CAN_RxHeaderTypeDef can2_rx_header;
/* ---------- CAN1 配置 ---------- */
CAN_RxFrame_TypeDef Can1RxFrame;
CAN_TxFrame_TypeDef Can1TxFrame = {
    .hcan = &hcan1,
    .Header.StdId = 0x00,
    .Header.RTR = CAN_RTR_DATA,
    .Header.IDE = CAN_ID_STD,
    .Header.DLC = 8, // 默认为 8 字节
    .Header.TransmitGlobalTime = DISABLE,
};

/* ---------- CAN2 配置 ---------- */
CAN_RxFrame_TypeDef Can2RxFrame;
CAN_TxFrame_TypeDef Can2TxFrame = {
    .hcan = &hcan2,
    .Header.StdId = 0x00,
    .Header.RTR = CAN_RTR_DATA,
    .Header.IDE = CAN_ID_STD,
    .Header.DLC = 8, // 默认为 8 字节
    .Header.TransmitGlobalTime = DISABLE,
};

/**
 * @brief 配置 CAN1 的滤波器
 * @note CAN1 使用 Filter Bank 0
 */
static void CAN1_Filter_Config(void) {
  CAN_FilterTypeDef Can1_FilterConfig;

  // --- 关键修改：切换到 16 位列表模式 (ID LIST MODE) ---
  // 16位列表模式可以配置 4 个独立的 ID，用于精确匹配两个目标 ID。

  Can1_FilterConfig.FilterBank = 0;
  Can1_FilterConfig.FilterMode = CAN_FILTERMODE_IDLIST; // 列表模式
  Can1_FilterConfig.FilterScale =
      CAN_FILTERSCALE_16BIT; // 16 位尺度 (两个 ID 槽位)

  // ID 映射规则: StdID << 5

  // FilterIdHigh (ID1): 0x1FF << 5 = 0x3FE0
  // 匹配 0x1FF
  Can1_FilterConfig.FilterIdHigh = 0x3FE0;

  // FilterIdLow (ID2): 0x200 << 5 = 0x4000
  // 匹配 0x200
  Can1_FilterConfig.FilterIdLow = 0x4000;

  // FilterMaskIdHigh 和 FilterMaskIdLow 在列表模式下用作 ID 3 和 ID 4。
  // 将它们配置为 0x0000，除非收到 ID=0 的消息，否则不会匹配。
  // 为了更安全地防止其他 ID 误匹配，也可以将它们设置为一个永远不会被发送的 ID
  // (例如 0xFFFF)。 这里保持 0x0000 以兼容 HAL 库的默认行为，但仅 0x1FF 和
  // 0x200 会触发。
  Can1_FilterConfig.FilterMaskIdHigh = 0x0000;
  Can1_FilterConfig.FilterMaskIdLow = 0x0000;

  Can1_FilterConfig.FilterFIFOAssignment = CAN_RX_FIFO0;
  Can1_FilterConfig.FilterActivation = ENABLE;
  Can1_FilterConfig.SlaveStartFilterBank = 14;

  if (HAL_CAN_ConfigFilter(&hcan1, &Can1_FilterConfig) != HAL_OK) {
    Error_Handler();
  }
}

/**
 * @brief 配置 CAN2 的滤波器
 * @note CAN2 使用 Filter Bank 14 (或更高，具体取决于 CubeMX 配置)
 */
static void CAN2_Filter_Config(void) {
  CAN_FilterTypeDef Can2_FilterConfig;

  Can2_FilterConfig.FilterBank = 14; // CAN2 使用 Filter Bank 14
  Can2_FilterConfig.FilterMode = CAN_FILTERMODE_IDMASK;
  Can2_FilterConfig.FilterScale = CAN_FILTERSCALE_32BIT;
  Can2_FilterConfig.FilterIdHigh = 0x0000;
  Can2_FilterConfig.FilterIdLow = 0x0000;
  Can2_FilterConfig.FilterMaskIdHigh = 0x0000;
  Can2_FilterConfig.FilterMaskIdLow = 0x0000;
  Can2_FilterConfig.FilterFIFOAssignment = CAN_RX_FIFO0; // 接收到 FIFO0
  Can2_FilterConfig.FilterActivation = ENABLE;
  // F105 中 CAN2 的滤波器配置依赖于 CAN1 的 SlaveStartFilterBank

  if (HAL_CAN_ConfigFilter(&hcan2, &Can2_FilterConfig) != HAL_OK) {
    Error_Handler();
  }
}

/* ---------- CAN1 & CAN2 初始化 ---------- */
void BSP_CAN_Init(void) {

  // 1. 配置 CAN1 和 CAN2 滤波器
  CAN1_Filter_Config();
  CAN2_Filter_Config();

  // 2. 激活中断
  if (HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING) !=
      HAL_OK) {
    Error_Handler();
  }
  if (HAL_CAN_ActivateNotification(&hcan2, CAN_IT_RX_FIFO0_MSG_PENDING) !=
      HAL_OK) {
    Error_Handler();
  }

  // 3. 启动 CAN 外设
  if (HAL_CAN_Start(&hcan1) != HAL_OK) {
    Error_Handler();
  }
  if (HAL_CAN_Start(&hcan2) != HAL_OK) {
    Error_Handler();
  }
}

/* ---------- CAN1 & CAN2 发送函数 ---------- */
/**
 * @brief 发送 CAN 消息
 * @param hcan: CAN 句柄 (&hcan1 或 &hcan2)
 * @param id: 消息 ID (StdId)
 * @param tx_data: 待发送的 8 字节数据
 */
void BSP_CAN_SendMsg(CAN_HandleTypeDef *hcan, uint16_t id, uint8_t *tx_data) {
  uint32_t mailbox;
  CAN_TxHeaderTypeDef tx_header = {
      .StdId = id,
      .RTR = CAN_RTR_DATA,
      .IDE = CAN_ID_STD,
      .DLC = 8,
      .TransmitGlobalTime = DISABLE,
  };

  // 确保 hcan 是有效的 CAN 句柄
  if (hcan == &hcan1) {
    // 使用 CAN1 的 TxHeader
  } else if (hcan == &hcan2) {
    // 使用 CAN2 的 TxHeader
  } else {
    return;
  }

  // 发送消息，使用 HAL_CAN_AddTxMessage 函数
  if (HAL_CAN_AddTxMessage(hcan, &tx_header, tx_data, &mailbox) != HAL_OK) {
  }
}

/* ---------- CAN1 & CAN2 接收中断回调函数 ---------- */

// 重新实现 HAL_CAN_RxFifo0MsgPendingCallback (标准 HAL 库的命名)
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan) {
  if (hcan == &hcan1) {
    // 处理 CAN1 接收到的消息
    uint8_t rx_data[8];
    HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &can1_rx_header, rx_data);
    if (can1_rx_header.StdId == TARGET_ID_1 ||
        can1_rx_header.StdId == TARGET_ID_2) {
      // 转发到 CAN2
      BSP_CAN_SendMsg(&hcan2, can1_rx_header.StdId, rx_data);
    }

  } else if (hcan == &hcan2) {
    // 处理 CAN2 接收到的消息
    uint8_t rx_data[8];
    HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &can2_rx_header, rx_data);
    M3508_CAN_RxCallback(can2_rx_header.StdId, rx_data); // 传入标识符和数据
    float_to_uint16_scaled(encoder_angle_deg, KTH7823_MAX_ANGLE_DEG,
                           &rx_data[6]);
    BSP_CAN_SendMsg(&hcan1, can2_rx_header.StdId, rx_data);
  }
}