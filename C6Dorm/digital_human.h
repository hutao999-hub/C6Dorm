#ifndef DORM_DIGITAL_HUMAN_H
#define DORM_DIGITAL_HUMAN_H

#include "dorm.h"

/* 数字人配色与字体由 ui.c 传入，保持与全局主题一致 */
typedef struct {
    HINSTANCE inst;
    HFONT font;
    HFONT fontBold;
    double scale;
    COLORREF bgTop, cardTop, cardBottom;
    COLORREF green, cyan, greenDim;
    COLORREF line, text, textDim;
    COLORREF alert, alertHi;
} DhStyle;

HWND dhCreate(HWND parent, const DhStyle *style);
void dhResize(int paneW, int paneH);
void dhTick(void);
void dhOnLogin(const char *name);
void dhOnLogout(void);
void dhOnFuncChange(int funcId);
void dhOnUrge(int unread);
void dhOnAction(int ok, const char *msg);
void dhOnMouseMove(int screenX, int screenY);

#endif
