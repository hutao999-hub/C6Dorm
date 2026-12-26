#include "dorm.h"

/* ========== 功能 2：水电表读数录入（控制台交互层） ==========
   纯业务校验、权限与数据隔离集中在 svc.c。
   ============================================================ */

static void todayDate(char *buf, int size)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    if (t == NULL || size < 9) {
        if (size > 0) buf[0] = '\0';
        return;
    }
    sprintf(buf, "%04d%02d%02d", t->tm_year + 1900, t->tm_mon + 1, t->tm_mday);
}

static int readMeterValue(const char *prompt, double *out)
{
    char buf[64];
    char *end;
    double v;
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0' || strchr(buf, '|') != NULL) return -1;
    v = strtod(buf, &end);
    if (end == buf || *end != '\0' || v < 0.0 || v > 100000000.0) return -1;
    *out = v;
    return 0;
}

static void printReadingRow(const Reading *r)
{
    colorPrint(CLR_LABEL, "  %s | %s | %s | %s | 水 %.2f->%.2f(%.2f) | 电 %.2f->%.2f(%.2f) | %s | %s\n",
           r->billId, r->dormId, r->month, r->date,
           r->waterPrev, r->waterCurr, r->waterCurr - r->waterPrev,
           r->elecPrev, r->elecCurr, r->elecCurr - r->elecPrev,
           r->operator, r->photoPath);
}

static void addReading(void)
{
    Reading rd;
    Reading prev;
    char dateBuf[16];
    char ans[16];
    char photo[MAX_PHOTO];
    char msg[SVC_MSG_SIZE];
    int waterCents = 0, elecCents = 0;
    int wPriceCents, ePriceCents;
    int hasPrev, rc;

    for (;;) {
        memset(&rd, 0, sizeof(rd));
        colorPrint(CLR_MENU, "\n--- 录入本期水电表读数（填完回显后确认）---\n");
        colorPrint(CLR_PROMPT, "宿舍号：");
        readLine(rd.dormId, sizeof(rd.dormId));
        if (rd.dormId[0] == '\0' || strchr(rd.dormId, '|') != NULL) {
            colorPrint(CLR_ERR, "宿舍号不能为空或包含 |。\n");
            continue;
        }
        if (!inScope(&g_currentUser, rd.dormId)) {
            colorPrint(CLR_ERR, "无权录入其他宿舍的读数！\n");
            return;
        }
        if (findDormById(rd.dormId) == NULL) {
            colorPrint(CLR_ERR, "宿舍 %s 不存在。\n", rd.dormId);
            continue;
        }
        colorPrint(CLR_PROMPT, "账期月份 YYYYMM：");
        readLine(rd.month, sizeof(rd.month));
        if (!isValidMonth(rd.month)) {
            colorPrint(CLR_ERR, "月份格式应为 YYYYMM（如 202612）。\n");
            continue;
        }
        if (findReading(rd.dormId, rd.month) != NULL) {
            colorPrint(CLR_ERR, "宿舍 %s 在 %s 已有读数记录，禁止重复录入！\n",
                   rd.dormId, rd.month);
            continue;
        }

        hasPrev = svcPrevReading(rd.dormId, rd.month, &prev);
        if (hasPrev) {
            rd.waterPrev = prev.waterCurr;
            rd.elecPrev = prev.elecCurr;
            colorPrint(CLR_ACCENT, "自动带出上月（%s）读数：水表 %.2f 吨，电表 %.2f 度\n",
                   prev.month, rd.waterPrev, rd.elecPrev);
        } else {
            colorPrint(CLR_WARN, "无历史读数，请填写初始上期读数。\n");
            if (readMeterValue("上期水表读数（吨）：", &rd.waterPrev) != 0 ||
                readMeterValue("上期电表读数（度）：", &rd.elecPrev) != 0) {
                colorPrint(CLR_ERR, "上期读数输入无效。\n");
                continue;
            }
        }
        if (readMeterValue("本期水表读数（吨）：", &rd.waterCurr) != 0 ||
            readMeterValue("本期电表读数（度）：", &rd.elecCurr) != 0) {
            colorPrint(CLR_ERR, "本期读数输入无效。\n");
            continue;
        }
        if (rd.waterCurr < rd.waterPrev || rd.elecCurr < rd.elecPrev) {
            colorPrint(CLR_ERR, "读数倒挂：本期读数不能小于上期读数，请重新填写！\n");
            continue;
        }
        todayDate(dateBuf, sizeof(dateBuf));
        colorPrint(CLR_PROMPT, "抄表日期 YYYYMMDD（留空默认今天 %s）：", dateBuf);
        readLine(dateBuf, sizeof(dateBuf));
        if (dateBuf[0] == '\0') todayDate(dateBuf, sizeof(dateBuf));
        if (!isValidDate(dateBuf)) {
            colorPrint(CLR_ERR, "抄表日期格式应为 YYYYMMDD。\n");
            continue;
        }
        strcpy(rd.date, dateBuf);
        strcpy(rd.operator, g_currentUser.name);
        colorPrint(CLR_PROMPT, "凭证照片本地路径（可留空，仅保存路径字符串）：");
        readLine(photo, sizeof(photo));
        if (strchr(photo, '|') != NULL) {
            colorPrint(CLR_ERR, "照片路径不能包含 |。\n");
            continue;
        }
        strcpy(rd.photoPath, photo);
        snprintf(rd.billId, sizeof(rd.billId), "B-%s-%s", rd.dormId, rd.month);
        if (strlen(rd.billId) >= sizeof(rd.billId) - 1) {
            colorPrint(CLR_ERR, "宿舍号过长，无法生成账单编号。\n");
            continue;
        }

        svcEstimateReading(&rd, &waterCents, &elecCents);
        wPriceCents = priceWaterCents(rd.month);
        ePriceCents = priceElecCents(rd.month);

        colorPrint(CLR_LABEL, "\n请核对读数信息：\n");
        colorPrint(CLR_VALUE, "  账单编号：【%s】  宿舍：【%s】  月份：【%s】  日期：【%s】\n",
               rd.billId, rd.dormId, rd.month, rd.date);
        colorPrint(CLR_LABEL, "  水表：%.2f -> %.2f，用量 %.2f 吨\n",
               rd.waterPrev, rd.waterCurr, rd.waterCurr - rd.waterPrev);
        colorPrint(CLR_LABEL, "  电表：%.2f -> %.2f，用量 %.2f 度\n",
               rd.elecPrev, rd.elecCurr, rd.elecCurr - rd.elecPrev);
        colorPrint(CLR_ACCENT, "  操作人：【%s】  照片路径：【%s】\n",
               rd.operator, rd.photoPath[0] ? rd.photoPath : "（未填写）");
        colorPrint(CLR_OK, "  按当月单价估算：水费 ");
        printMoney(waterCents);
        colorPrint(CLR_OK, " 元，电费 ");
        printMoney(elecCents);
        colorPrint(CLR_OK, " 元，合计 ");
        printMoney(waterCents + elecCents);
        colorPrint(CLR_DIM, " 元（最终以全员确认后的账单核算为准）\n");
        if (wPriceCents == 0 || ePriceCents == 0)
            colorPrint(CLR_WARN, "  提示：该月份尚无单价配置，请先在功能 3 配置单价。\n");
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcAddReading(&rd, msg, sizeof(msg));
        if (rc == SVC_OK)
            colorPrint(CLR_OK, "%s\n", msg);
        else
            colorPrint(CLR_ERR, "%s\n", msg);
        if (rc == SVC_OK || rc == SVC_ERR_MEM || rc == SVC_ERR_PERM || rc == SVC_ERR_IO)
            return;
    }
}

static void listReadings(void)
{
    char dormId[MAX_DORM];
    char month[8];
    Reading *r;
    int count = 0;

    colorPrint(CLR_PROMPT, "宿舍号（留空查看权限范围内全部宿舍）：");
    readLine(dormId, sizeof(dormId));
    if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
        colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
        return;
    }
    colorPrint(CLR_PROMPT, "账期月份 YYYYMM（留空查看全部）：");
    readLine(month, sizeof(month));
    if (month[0] != '\0' && !isValidMonth(month)) {
        colorPrint(CLR_ERR, "月份格式应为 YYYYMM。\n");
        return;
    }
    colorPrint(CLR_TITLE, "\n----- 水电表读数记录 -----\n");
    for (r = g_readings; r; r = r->next) {
        if (!inScope(&g_currentUser, r->dormId)) continue;
        if (dormId[0] != '\0' && strcmp(r->dormId, dormId) != 0) continue;
        if (month[0] != '\0' && strcmp(r->month, month) != 0) continue;
        printReadingRow(r);
        count++;
    }
    colorPrint(CLR_DIM, "  共 %d 条记录。\n", count);
}

void readingManage(void)
{
    int choice;

    if (!canAccess(g_currentUser.role, 2)) {
        colorPrint(CLR_ERR, "权限不足，您无权使用水电表读数录入！\n");
        return;
    }
    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 水电表读数录入（%s）========\n", roleName(g_currentUser.role));
        colorPrint(CLR_ACCENT, "  1. 录入本期读数      2. 查看读数记录\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        switch (choice) {
        case 1:  addReading(); break;
        case 2:  listReadings(); break;
        case 0:  return;
        default: colorPrint(CLR_ERR, "无效选择，请重新输入。\n"); break;
        }
    }
}
