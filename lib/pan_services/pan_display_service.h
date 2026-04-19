/**
 * @file pan_display_service.h
 * @brief PAN OLED 显示服务头文件
 * @version 1.0
 * 
 * 封装 Adafruit_SSD1306 库，提供模式、点位、状态显示功能。
 */

#ifndef PAN_DISPLAY_SERVICE_H
#define PAN_DISPLAY_SERVICE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================================================================
 * 类型定义
 *============================================================================*/

/**
 * @brief 点位坐标类型（角度值）
 */
typedef struct {
    int16_t x;      /* 水平舵机角度 */
    int16_t y;      /* 垂直舵机角度 */
} PAN_Point_t;

/*============================================================================
 * 公共接口
 *============================================================================*/

/**
 * @brief 初始化 OLED 显示屏
 * @return true  成功
 * @return false 失败
 */
bool PAN_DisplayService_Init(void);

/**
 * @brief 清屏
 */
void PAN_DisplayService_Clear(void);

/**
 * @brief 显示当前模式
 * @param mode 模式编号：1 或 2
 */
void PAN_DisplayService_ShowMode(uint8_t mode);

/**
 * @brief 显示四个保存点状态及坐标
 * @param points 四个点坐标数组（可为 NULL，此时仅显示“未保存”）
 * @param count  有效点个数（0~4）
 */
void PAN_DisplayService_ShowPoints(const PAN_Point_t *points, uint8_t count);

/**
 * @brief 显示底部状态栏文字
 * @param status 状态字符串
 */
void PAN_DisplayService_ShowStatus(const char *status);

/**
 * @brief 将显示缓冲区内容刷新到屏幕
 * @note 其他显示函数仅修改缓冲区，需调用此函数完成刷新。
 */
void PAN_DisplayService_Update(void);

#ifdef __cplusplus
}
#endif

#endif /* PAN_DISPLAY_SERVICE_H */