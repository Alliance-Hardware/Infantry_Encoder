#ifndef APP_CANMSG_TRANSFOR_H
#define APP_CANMSG_TRANSFOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void RMCS_RxMsgBuffer_Init(void);
/**
 * @brief 处理从 CAN1 接收到的数据，并决定是否转发为 M3508 控制命令。
 * * 只有当接收到的 ID (stdId) 与当前配置的活动控制 ID
 * (g_flash_data.led_flash_count) 匹配时，数据才会被转发到 CAN2。
 *
 * @param stdId 接收到的标准 CAN ID (期望是 0x1FF 或 0x200)。
 * @param rx_data 接收到的 8 字节数据。
 */
void CAN1_RxData_Handler(uint16_t stdId, const uint8_t rx_data[8]);

#ifdef __cplusplus
}
#endif

#endif // APP_CANMSG_TRANSFOR_H