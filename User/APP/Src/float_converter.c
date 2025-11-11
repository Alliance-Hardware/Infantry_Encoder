#include "float_converter.h"
#include <math.h>   // 引入 roundf, fabsf
#include <string.h> // For memcpy

/**
 * @brief 将一个浮点数转换为4字节的 uint8_t 数组。
 *
 * 使用联合体 (union) 来实现浮点数和字节数组之间的内存共享。
 * 通过 memcpy 确保内存安全地复制。
 *
 * @param f_val 要转换的浮点数。
 * @param u8_array 存储4字节结果的数组指针（必须至少有4字节空间）。
 */
void float_to_uint8(float f_val, uint8_t u8_array[4]) {
  FloatUnion_t data;
  // 将浮点数值赋给联合体中的 float 成员
  data.f = f_val;

  // 将联合体的4个字节复制到目标数组。
  // 这利用了联合体的特性，直接访问浮点数的底层字节表示。
  memcpy(u8_array, data.u8, 4);
}

/**
 * @brief 将4字节的 uint8_t 数组转换为浮点数。
 *
 * @param u8_array 包含浮点数4字节数据的数组指针。
 * @return float 转换得到的浮点数。
 */
float uint8_to_float(const uint8_t u8_array[4]) {
  FloatUnion_t data;

  // 将输入的4个字节复制到联合体的字节数组部分
  memcpy(data.u8, u8_array, 4);

  // 直接读取联合体的浮点数成员，完成反向转换
  return data.f;
}

// ----------------------------------------------------------------
// 核心：浮点数到 2 字节 uint16_t 的有损转换 (定点缩放)
// ----------------------------------------------------------------

/**
 * @brief 将浮点数缩放到 uint16_t 范围并转换为2字节数组 (有损)。
 * * 该函数将 f_val 线性映射到 [0, 65535] 的整数范围。
 *
 * @param f_val 要转换的浮点数。
 * @param max_range 浮点数最大有效值 (例如 360.0f)。
 * @param u8_array 存储2字节结果的数组指针（将从这里写入 tx_data[6] 和
 * tx_data[7]）。
 */
void float_to_uint16_scaled(float f_val, float max_range, uint8_t u8_array[2]) {
  // 假设值不能为负，并限制在最大范围内
  if (f_val < 0.0f)
    f_val = 0.0f;
  if (f_val > max_range)
    f_val = max_range;

  // 计算缩放因子：将值映射到 [0, 65535] 范围
  // 使用 65535.0f 确保当 f_val == max_range 时，scaled_int 恰好为 65535
  const float SCALE_FACTOR = 65535.0f / max_range;

  // 缩放并四舍五入到最近的整数
  uint16_t scaled_int = (uint16_t)roundf(f_val * SCALE_FACTOR);

  // 使用联合体安全地获取 uint16_t 的 2 字节表示
  union {
    uint16_t u16;
    uint8_t u8[2];
  } data;
  data.u16 = scaled_int;

  // 将 2 字节复制到目标数组 (tx_data[6], tx_data[7])
  memcpy(u8_array, data.u8, 2);
}

/**
 * @brief 将 2 字节 uint16_t 数组转换为浮点数 (反向缩放)。
 *
 * @param u8_array 包含 uint16_t 2字节数据的数组指针。
 * @param max_range 浮点数最大有效值 (必须与发送端一致)。
 * @return float 反向转换得到的浮点数。
 */
float uint16_to_float_scaled(const uint8_t u8_array[2], float max_range) {
  // 将 2 字节复制到联合体以获取 uint16_t 值
  union {
    uint16_t u16;
    uint8_t u8[2];
  } data;
  memcpy(data.u8, u8_array, 2);

  uint16_t received_int = data.u16;

  // 反向计算浮点数
  // float_value = uint16_value * (max_range / 65535.0f)
  return (float)received_int * (max_range / 65535.0f);
}
