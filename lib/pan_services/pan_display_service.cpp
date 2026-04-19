/**
 * @file pan_display_service.c
 * @brief PAN OLED 显示服务实现
 */

#include "pan_display_service.h"
#include "pan_bsp.h"
#include "pan_osal.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

/*============================================================================
 * 内部配置
 *============================================================================*/

#define SCREEN_WIDTH    128
#define SCREEN_HEIGHT   64
#define OLED_RESET      -1  /* 无复位引脚 */

/*============================================================================
 * 内部变量
 *============================================================================*/

static Adafruit_SSD1306 *pDisplay = NULL;

/*============================================================================
 * 公共接口实现
 *============================================================================*/

bool PAN_DisplayService_Init(void)
{
    /* 初始化 I2C */
    Wire.setSDA(PAN_BSP_I2C_SDA_PIN);
    Wire.setSCL(PAN_BSP_I2C_SCL_PIN);
    Wire.begin();

    /* 创建 SSD1306 对象 */
    pDisplay = new Adafruit_SSD1306(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
    if (pDisplay == NULL) return false;

    if (!pDisplay->begin(SSD1306_SWITCHCAPVCC, PAN_BSP_OLED_ADDR)) {
        delete pDisplay;
        pDisplay = NULL;
        return false;
    }

    pDisplay->clearDisplay();
    pDisplay->setTextSize(1);
    pDisplay->setTextColor(SSD1306_WHITE);
    pDisplay->display();

    return true;
}

void PAN_DisplayService_Clear(void)
{
    if (pDisplay == NULL) return;
    pDisplay->clearDisplay();
}

void PAN_DisplayService_ShowMode(uint8_t mode)
{
    if (pDisplay == NULL) return;
    pDisplay->setCursor(0, 0);
    pDisplay->print("Mode: ");
    pDisplay->println(mode);
}

void PAN_DisplayService_ShowPoints(const PAN_Point_t *points, uint8_t count)
{
    if (pDisplay == NULL) return;
    pDisplay->setCursor(0, 16);
    pDisplay->println("Saved Points:");

    const char labels[] = {'A', 'B', 'C', 'D'};
    for (uint8_t i = 0; i < 4; i++) {
        pDisplay->setCursor(8, 28 + i * 8);
        pDisplay->print(labels[i]);
        pDisplay->print(": ");
        if (i < count && points != NULL) {
            pDisplay->print(points[i].x);
            pDisplay->print(",");
            pDisplay->print(points[i].y);
        } else {
            pDisplay->print("---");
        }
    }
}

void PAN_DisplayService_ShowStatus(const char *status)
{
    if (pDisplay == NULL) return;
    pDisplay->setCursor(0, SCREEN_HEIGHT - 8);
    pDisplay->print(status);
}

void PAN_DisplayService_Update(void)
{
    if (pDisplay == NULL) return;
    pDisplay->display();
}