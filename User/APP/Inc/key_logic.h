// key_logic.h (片段)
#ifndef KEY_LOGIC_H
#define KEY_LOGIC_H

#include "main.h"

// --- 新增函数声明 ---
void Key_Logic_Init(void);
void Key_Logic_Task(void);

// --- 新增全局状态变量声明 (如果需要外部访问) ---
// extern uint32_t g_tap_count; // 记录点按次数 (这里我们将其保持在 .c 文件内部)

#endif // KEY_LOGIC_H