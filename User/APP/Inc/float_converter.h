#ifndef FLOAT_CONVERTER_H
#define FLOAT_CONVERTER_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief 联合体定义，用于实现 float 和 uint8_t 数组之间的零开销转换。
 *
 * 这种转换方法依赖于系统的字节序（Endianness）。在常见的小端序
 * (Little-Endian) 系统中（如 x86, STM32），它能直接按字节存储和读取。
 */
typedef union {
  float f;       // 浮点数形式 (4字节)
  uint8_t u8[4]; // 字节数组形式 (4字节)
} FloatUnion_t;

/**
 * @brief 将一个浮点数转换为4字节的 uint8_t 数组，便于CAN发送。
 *
 * @param f_val 要转换的浮点数。
 * @param u8_array 存储4字节结果的数组指针（必须至少有4字节空间）。
 */
void float_to_uint8(float f_val, uint8_t u8_array[4]);

/**
 * @brief 将4字节的 uint8_t 数组转换为浮点数，便于CAN接收。
 *
 * @param u8_array 包含浮点数4字节数据的数组指针。
 * @return float 转换得到的浮点数。
 */
float uint8_to_float(const uint8_t u8_array[4]);

/**
 * @brief 将浮点数缩放到 uint16_t 范围并转换为2字节数组 (有损)。
 * * 该函数将 f_val 线性映射到 [0, 65535] 的整数范围。
 *
 * @param f_val 要转换的浮点数。
 * @param max_range 浮点数最大有效值 (例如 360.0f)。
 * @param u8_array 存储2字节结果的数组指针（将从这里写入 tx_data[6] 和
 * tx_data[7]）。
 */
void float_to_uint16_scaled(float f_val, float max_range, uint8_t u8_array[2]);
/**
 * @brief 将2字节数组转换回浮点数，基于给定的最大范围 (有损)。
 * * 该函数将 uint16_t 范围的整数线性映射回 [0, max_range] 的浮点数。
 *
 * @param u8_array 包含2字节数据的数组指针（通常来自 rx_data[6] 和
 * rx_data[7]）。
 * @param max_range 浮点数最大有效值 (例如 360.0f)。
 * @return float 转换得到的浮点数。
 */
float uint16_scaled_to_float(const uint8_t u8_array[2], float max_range);
#endif // FLOAT_CONVERTER_H