#include "dorm.h"

/* ========== 功能 3：水电单价配置（控制台交互层） ==========
   纯业务校验与保存集中在 svc.c。
   ============================================================ */

static PriceConfig *displayPrice(const char *month)
{
    PriceConfig *p;
    for (p = g_prices; p; p = p->next) {
        if (strcmp(p->month, month) == 0) return p;
    }
    return NULL;
}

static void printPriceRow(const PriceConfig *p)
{
    colorPrint(CLR_LABEL, "  %s | 水 %.2f 元/吨（%d 分/吨） | 电 %.2f 元/度（%d 分/度）\n",
           p->month, p->waterPrice, priceToCents(p->waterPrice),
           p->elecPrice, priceToCents(p->elecPrice));
}

static void listPrices(void)
{
    PriceConfig *arr[128];
    PriceConfig *p;
    int count = 0;
    int i, j;

    for (p = g_prices; p && count < 128; p = p->next) arr[count++] = p;
    for (i = 1; i < count; i++) {
        for (j = i; j > 0 && strcmp(arr[j - 1]->month, arr[j]->month) > 0; j--) {
            PriceConfig *tmp = arr[j - 1];
            arr[j - 1] = arr[j];
            arr[j] = tmp;
        }
    }
    colorPrint(CLR_TITLE, "\n----- 水电单价配置（共 %d 条，按月份升序）-----\n", count);
    for (i = 0; i < count; i++) printPriceRow(arr[i]);
    if (count == 0) colorPrint(CLR_WARN, "  暂无单价配置，请先新增。\n");
}

static int readPriceValue(const char *prompt, double *out)
{
    char buf[64];
    char *end;
    double v;
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0' || strchr(buf, '|') != NULL) return -1;
    v = strtod(buf, &end);
    if (end == buf || *end != '\0' || v < 0.0 || v > 1000.0) return -1;
    *out = v;
    return 0;
}

static void editPrice(void)
{
    char month[8];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    char wbuf[64], ebuf[64];
    double waterYuan, elecYuan;
    int waterCents, elecCents;
    PriceConfig *p;
    int rc;

    for (;;) {
        colorPrint(CLR_MENU, "\n--- 新增 / 按月修改单价（填完回显后确认）---\n");
        colorPrint(CLR_PROMPT, "生效月份 YYYYMM：");
        readLine(month, sizeof(month));
        if (!isValidMonth(month)) {
            colorPrint(CLR_ERR, "月份格式应为 YYYYMM（如 202612）。\n");
            continue;
        }
        if (readPriceValue("水单价（元/吨）：", &waterYuan) != 0 ||
            readPriceValue("电单价（元/度）：", &elecYuan) != 0) {
            colorPrint(CLR_ERR, "单价应为 0 ~ 1000 之间的数字。\n");
            continue;
        }
        waterCents = priceToCents(waterYuan);
        elecCents = priceToCents(elecYuan);
        sprintf(wbuf, "%.2f", waterCents / 100.0);
        sprintf(ebuf, "%.2f", elecCents / 100.0);
        p = displayPrice(month);
        colorPrint(CLR_LABEL, "\n请核对单价配置：\n");
        colorPrint(CLR_VALUE, "  生效月份：【%s】\n", month);
        colorPrint(CLR_OK, "  水单价：【%s 元/吨】 = %d 分/吨\n", wbuf, waterCents);
        colorPrint(CLR_ACCENT, "  电单价：【%s 元/度】 = %d 分/度\n", ebuf, elecCents);
        if (p != NULL) {
            colorPrint(CLR_WARN, "  注意：该月已有配置（水 %.2f / 电 %.2f），保存将覆盖。\n",
                   p->waterPrice, p->elecPrice);
        }
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcSetPrice(month, waterCents, elecCents, msg, sizeof(msg));
        if (rc == SVC_OK)
            colorPrint(CLR_OK, "%s\n", msg);
        else
            colorPrint(CLR_ERR, "%s\n", msg);
        return;
    }
}

static void deletePrice(void)
{
    char month[8];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    PriceConfig *p;
    int rc;

    colorPrint(CLR_PROMPT, "请输入要删除配置的生效月份 YYYYMM：");
    readLine(month, sizeof(month));
    if (!isValidMonth(month)) {
        colorPrint(CLR_ERR, "月份格式应为 YYYYMM。\n");
        return;
    }
    p = displayPrice(month);
    if (p == NULL) {
        colorPrint(CLR_ERR, "未找到 %s 的单价配置。\n", month);
        return;
    }
    colorPrint(CLR_LABEL, "\n待删除配置：\n");
    printPriceRow(p);
    colorPrint(CLR_WARN, "是否正确？(Y 保存删除 / N 取消 / Q 取消)：");
    readLine(ans, sizeof(ans));
    if (ans[0] != 'Y' && ans[0] != 'y') return;

    rc = svcDeletePrice(month, msg, sizeof(msg));
    if (rc == SVC_OK)
        colorPrint(CLR_OK, "%s\n", msg);
    else
        colorPrint(CLR_ERR, "%s\n", msg);
}

void priceManage(void)
{
    int choice;

    if (!canAccess(g_currentUser.role, 3)) {
        colorPrint(CLR_ERR, "权限不足，您无权使用水电单价配置！\n");
        return;
    }
    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 水电单价配置（管理员）========\n");
        colorPrint(CLR_ACCENT, "  1. 查看单价配置      2. 新增 / 按月修改单价\n");
        colorPrint(CLR_DIM, "  3. 删除某月配置      0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        switch (choice) {
        case 1:  listPrices(); break;
        case 2:  editPrice(); break;
        case 3:  deletePrice(); break;
        case 0:  return;
        default: colorPrint(CLR_ERR, "无效选择，请重新输入。\n"); break;
        }
    }
}
