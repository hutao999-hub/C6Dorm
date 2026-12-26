#ifndef DORM_QR_H
#define DORM_QR_H

/* 纯 C 实现 QR Code 编码器（ISO/IEC 18004，字节模式，纠错级别 M，版本 1-6） */
#define QR_MAX_VER  6
#define QR_MAX_SIZE (17 + 4 * QR_MAX_VER)   /* 41 */

typedef struct {
    int size;                                     /* 模块边长：21/25/29/33/37/41 */
    int version;                                  /* 1-6 */
    unsigned char modules[QR_MAX_SIZE][QR_MAX_SIZE]; /* 1=黑，0=白 */
} QrMatrix;

/* 生成二维码矩阵：text 为待编码文本（ASCII/UTF-8 字节流），返回 0 成功，负数为失败 */
int qrGenerate(const char *text, QrMatrix *out);

/* 读取渠道对应的收款码内容（paycodes.txt：渠道|内容），未配置时返回内置演示链接 */
const char *qrPayContent(const char *channel);

#endif
