## 1. 口头/文档沟通

> “OSAL 层已经封装好了 FreeRTOS 的核心 API，你们 APP 层**不需要直接包含** `<STM32FreeRTOS.h>` 或任何 FreeRTOS 头文件，只需要 `#include "pan_osal.h"` 即可。所有任务、队列、信号量、互斥量的创建和使用都通过 `PAN_` 前缀的函数完成。”

## 2. 提供一份简短的使用指南（可写在邮件或注释里）

### 示例：创建任务
```c
#include "pan_osal.h"

void vAppTask(void *pvParameters) {
    while (1) {
        // 业务逻辑
        PAN_DelayMs(100);
    }
}

void some_init_function(void) {
    TaskHandle_t task = NULL;
    if (PAN_TaskCreate(vAppTask, "AppTask", 256, NULL, 2, &task)) {
        // 创建成功
    } else {
        // 创建失败（栈不足等）
    }
}
```

### 示例：队列收发
```c
PAN_QueueHandle_t queue;

// 创建队列，每条消息 4 字节，长度 10
PAN_QueueCreate(10, 4, &queue);

// 发送
uint32_t val = 100;
PAN_QueueSend(queue, &val, portMAX_DELAY);

// 接收
uint32_t recv;
PAN_QueueReceive(queue, &recv, portMAX_DELAY);
```

### 示例：信号量同步
```c
PAN_SemaphoreHandle_t sem;

PAN_SemaphoreCreateBinary(&sem);

// 任务1等待
PAN_SemaphoreTake(sem, portMAX_DELAY);

// 任务2/中断给出
PAN_SemaphoreGive(sem);
```

## 3. 关键注意事项（必须告知）

| 注意点 | 说明 |
| :--- | :--- |
| **栈大小单位** | `usStackDepth` 是**字**（4字节），例如 256 = 1024 字节 |
| **优先级范围** | 0 最低，数值越大优先级越高，建议 APP 层任务优先级 1~3 |
| **超时参数** | `xTicksToWait` 使用 `pdMS_TO_TICKS(ms)` 转换，或 `portMAX_DELAY` 无限等待 |
| **中断中使用** | 在中断中只能调用 `PAN_SemaphoreGive`（以及队列发送的 `FromISR` 版本，如需可扩展） |
| **头文件包含** | APP 层 `.c` 文件只需 `#include "pan_osal.h"`，不要再包含 FreeRTOS 头文件 |

## 4. 对接交付物清单

- ✅ `pan_osal.h` 头文件
- ✅ `pan_osal.c` 源文件（APP 层一般不需要关心实现，但需一起编译）
- ✅ 上述使用示例（可放在 `pan_osal.h` 的注释中，或单独一个 `README_OSAL.md`）

## 5. 对接话术参考

> “我这边 OSAL 层已经准备好了，头文件是 `pan_osal.h`，所有 API 都以 `PAN_` 开头。你们 APP 层创建任务、队列、信号量都调用这些函数就行，不用关心底层是 FreeRTOS 还是别的 RTOS。我发你一份简短示例，照着用就可以了。如果有特殊需求比如中断中给信号量，告诉我，我可以再加一个 `FromISR` 版本。”
