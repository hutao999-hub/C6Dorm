#include "dorm.h"

/* ========== 功能 4：分摊规则与全员确认（控制台交互层） ==========
   分摊核算、电器权值、确认与倒计时逻辑集中在 svc.c。
   ============================================================ */

static int readIntRange(const char *prompt, int minV, int maxV, int *out)
{
    char buf[64];
    char *end;
    long v;
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0') return -1;
    v = strtol(buf, &end, 10);
    if (end == buf || *end != '\0' || v < minV || v > maxV) return -1;
    *out = (int)v;
    return 0;
}

static int readDoubleRange(const char *prompt, double minV, double maxV, double *out)
{
    char buf[64];
    char *end;
    double v;
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    if (buf[0] == '\0') return -1;
    v = strtod(buf, &end);
    if (end == buf || *end != '\0' || v < minV || v > maxV) return -1;
    *out = v;
    return 0;
}

void printBillHeader(const Bill *b)
{
    char when[64];
    formatDeadline(b->confirmDeadline, when, sizeof(when));
    colorPrint(CLR_VALUE, "  账单编号：【%s】  宿舍：【%s】  账期：【%s】\n",
               b->billId, b->dormId, b->period);
    colorPrint(CLR_LABEL, "  分摊模式：【%s】  确认截止：【%s】  全员确认：%s%s\n",
               modeName(b->mode), when,
               b->allConfirmed ? "是" : "否",
               b->autoConfirmed ? "（超时自动确认留痕）" : "");
    if (b->totalCents > 0) {
        colorPrint(CLR_OK, "  水费 ");
        printMoney(b->totalWaterCents);
        colorPrint(CLR_OK, " 元 + 电费 ");
        printMoney(b->totalElecCents);
        colorPrint(CLR_OK, " 元 = 合计 ");
        printMoney(b->totalCents);
        colorPrint(CLR_OK, " 元\n");
    }
}

void printBillItems(const Bill *b)
{
    BillItem *it;
    Appliance *ap;
    int count = 0;

    colorPrint(CLR_LABEL, "  学号 | 姓名 | 在宿 | 能耗权值(Wh) | 确认 | 应付(元) | 电器明细\n");
    colorPrint(CLR_DIM, "  ------------------------------------------------------------------------\n");
    for (it = b->items; it; it = it->next) {
        colorPrint(CLR_NORMAL, "  %s | %s | %s | %ld | %s | ",
                   it->stuId, it->name, it->active ? "是" : "否",
                   it->weight, it->confirmed ? "已确认" : "未确认");
        if (it->active && b->totalCents > 0)
            printMoney(it->payCents);
        else
            colorPrint(CLR_DIM, "未核算");
        colorPrint(CLR_NORMAL, " | ");
        if (it->appliances == NULL) {
            colorPrint(CLR_DIM, "（无）\n");
        } else {
            int first = 1;
            for (ap = it->appliances; ap; ap = ap->next) {
                if (first) {
                    colorPrint(CLR_LABEL, "%s %dW×%.2fh", ap->name, ap->powerW, ap->hours);
                    first = 0;
                } else {
                    colorPrint(CLR_LABEL, "；%s %dW×%.2fh", ap->name, ap->powerW, ap->hours);
                }
                if (ap->powerW > 800)
                    colorPrint(CLR_ERR, "[超800W]");
            }
            colorPrint(CLR_NORMAL, "\n");
        }
        count++;
    }
    colorPrint(CLR_DIM, "  共 %d 条明细。\n", count);
}

static void printSvcResult(int rc, const char *msg)
{
    if (rc == SVC_OK)
        colorPrint(strstr(msg, "违规用电提醒") ? CLR_WARN : CLR_OK, "%s\n", msg);
    else
        colorPrint(CLR_ERR, "%s\n", msg);
}

/* 宿舍长默认本宿舍；管理员可指定任意宿舍 */
static Bill *openBill(void)
{
    char dormId[MAX_DORM];
    char month[8];
    char msg[SVC_MSG_SIZE];
    int rc;

    if (g_currentUser.role != ROLE_ADMIN)
        strcpy(dormId, g_currentUser.dormId);
    else
        strcpy(dormId, "");
    colorPrint(CLR_PROMPT, "宿舍号（宿舍长默认 %s）：", g_currentUser.dormId);
    readLine(dormId, sizeof(dormId));
    if (dormId[0] == '\0') strcpy(dormId, g_currentUser.dormId);
    if (!inScope(&g_currentUser, dormId)) {
        colorPrint(CLR_ERR, "无权操作该宿舍数据！\n");
        return NULL;
    }
    colorPrint(CLR_PROMPT, "账期月份 YYYYMM：");
    readLine(month, sizeof(month));
    if (!isValidMonth(month)) {
        colorPrint(CLR_ERR, "月份格式应为 YYYYMM。\n");
        return NULL;
    }
    rc = svcGetOrCreateBill(dormId, month, msg, sizeof(msg));
    if (rc != SVC_OK) {
        colorPrint(CLR_ERR, "%s\n", msg);
        return NULL;
    }
    return findBill(dormId, month);
}

static void chooseMode(void)
{
    Bill *b = openBill();
    char ans[16];
    char msg[SVC_MSG_SIZE];
    int choice, rc;

    if (b == NULL) return;
    colorPrint(CLR_TITLE, "\n----- 当前分摊设置 -----\n");
    printBillHeader(b);
    for (;;) {
        colorPrint(CLR_MENU, "  0. 均摊（按在宿人数）  1. 能耗加权（默认）  2. 自定义权重\n");
        if (readIntRange("请选择分摊模式：", 0, 2, &choice) != 0) {
            colorPrint(CLR_ERR, "模式输入无效。\n");
            continue;
        }
        colorPrint(CLR_LABEL, "\n请核对：将宿舍 %s 账期 %s 的分摊模式设为【%s】\n",
                   b->dormId, b->period, modeName((ShareMode)choice));
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcSetShareMode(b->dormId, b->period, (ShareMode)choice, msg, sizeof(msg));
        printSvcResult(rc, msg);
        return;
    }
}

static void addAppliance(void)
{
    Bill *b = openBill();
    char stuId[MAX_ID];
    char name[32];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    int powerW, rc, again;
    double hours;

    if (b == NULL) return;
    colorPrint(CLR_TITLE, "\n----- 本期在宿成员电器明细 -----\n");
    printBillItems(b);
    colorPrint(CLR_PROMPT, "请输入成员学号：");
    readLine(stuId, sizeof(stuId));
    if (findBillItem(b, stuId) == NULL || !findBillItem(b, stuId)->active) {
        colorPrint(CLR_ERR, "该学号不是本期在宿分摊成员。\n");
        return;
    }
    for (;;) {
        colorPrint(CLR_MENU, "\n--- 录入电器明细（填完回显后确认）---\n");
        colorPrint(CLR_PROMPT, "电器名称：");
        readLine(name, sizeof(name));
        if (name[0] == '\0' || strchr(name, '|') != NULL) {
            colorPrint(CLR_ERR, "电器名称不能为空或包含 |。\n");
            continue;
        }
        if (readIntRange("功率（W）：", 1, 10000, &powerW) != 0 ||
            readDoubleRange("使用时长（小时）：", 0.01, 1000.0, &hours) != 0) {
            colorPrint(CLR_ERR, "功率应为 1~10000 W，使用时长应为 0~1000 小时。\n");
            continue;
        }
        colorPrint(CLR_LABEL, "\n请核对电器明细：成员【%s】 电器【%s】 功率【%d W】 时长【%.2f h】\n",
                   stuId, name, powerW, hours);
        if (powerW > 800)
            colorPrint(CLR_WARN, "  提醒：超过 800W 阈值，属于违规用电，将打印预警！\n");
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcAddAppliance(b->dormId, b->period, stuId, name, powerW, hours, msg, sizeof(msg));
        printSvcResult(rc, msg);
        if (rc != SVC_OK) return;
        colorPrint(CLR_WARN, "是否继续录入该成员的其他电器？(Y 继续 / N 返回)：");
        readLine(ans, sizeof(ans));
        again = (ans[0] == 'Y' || ans[0] == 'y');
        if (!again) return;
    }
}

static void setCustomWeight(void)
{
    Bill *b = openBill();
    char stuId[MAX_ID];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    int weight, rc;

    if (b == NULL) return;
    printBillItems(b);
    colorPrint(CLR_PROMPT, "请输入成员学号：");
    readLine(stuId, sizeof(stuId));
    for (;;) {
        if (readIntRange("自定义能耗权值（Wh，0 ~ 2147483647）：", 0, 2147483647, &weight) != 0) {
            colorPrint(CLR_ERR, "权值输入无效。\n");
            continue;
        }
        colorPrint(CLR_LABEL, "\n请核对：成员【%s】自定义权值设为【%d Wh】，模式切至自定义权重\n",
                   stuId, weight);
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcSetCustomWeight(b->dormId, b->period, stuId, (long)weight, msg, sizeof(msg));
        printSvcResult(rc, msg);
        return;
    }
}

static void showUnconfirmed(void)
{
    Bill *b = openBill();
    BillItem *it;
    int unconfirmed = 0;

    if (b == NULL) return;
    colorPrint(CLR_TITLE, "\n----- 确认名单与倒计时 -----\n");
    printBillHeader(b);
    printBillItems(b);
    colorPrint(CLR_LABEL, "未确认名单：\n");
    for (it = b->items; it; it = it->next) {
        if (!it->active || it->confirmed) continue;
        colorPrint(CLR_WARN, "  %s（%s）\n", it->stuId, it->name);
        unconfirmed++;
    }
    if (unconfirmed == 0)
        colorPrint(CLR_OK, "  全员已确认。\n");
    else
        colorPrint(CLR_WARN, "  共 %d 人未确认（舍友可在功能 5 查看本期账单后确认，或等待倒计时自动确认）。\n",
                   unconfirmed);
}

static void setDeadline(void)
{
    Bill *b = openBill();
    char ans[16];
    char msg[SVC_MSG_SIZE];
    char when[64];
    int hours, rc;

    if (b == NULL) return;
    for (;;) {
        if (readIntRange("确认倒计时（小时，0 表示立即到期，最大 720）：", 0, 720, &hours) != 0) {
            colorPrint(CLR_ERR, "倒计时小时数应为 0 ~ 720。\n");
            continue;
        }
        formatDeadline(time(NULL) + (time_t)hours * 3600, when, sizeof(when));
        colorPrint(CLR_LABEL, "\n请核对：宿舍 %s 账期 %s 的确认倒计时设为【%d 小时】，截止时间【%s】\n",
                   b->dormId, b->period, hours, when);
        colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
        readLine(ans, sizeof(ans));
        if (ans[0] == 'Q' || ans[0] == 'q') return;
        if (ans[0] != 'Y' && ans[0] != 'y') continue;

        rc = svcSetDeadline(b->dormId, b->period, hours, msg, sizeof(msg));
        printSvcResult(rc, msg);
        return;
    }
}

static void calcAndShow(void)
{
    Bill *b = openBill();
    char ans[16];
    char msg[SVC_MSG_SIZE];
    BillItem *it;
    int unconfirmed = 0;

    if (b == NULL) return;
    colorPrint(CLR_TITLE, "\n----- 本期账单核算 -----\n");
    printBillHeader(b);
    for (it = b->items; it; it = it->next)
        if (it->active && !it->confirmed) unconfirmed++;
    if (unconfirmed > 0) {
        colorPrint(CLR_WARN, "尚有 %d 人未确认，暂不能核算；未确认名单：\n", unconfirmed);
        for (it = b->items; it; it = it->next)
            if (it->active && !it->confirmed)
                colorPrint(CLR_WARN, "  %s（%s）\n", it->stuId, it->name);
        return;
    }
    colorPrint(CLR_LABEL, "全员已确认。是否按【%s】核算本期账单？(Y 核算 / N 取消)：",
               modeName(b->mode));
    readLine(ans, sizeof(ans));
    if (ans[0] != 'Y' && ans[0] != 'y') return;

    if (svcCalcBill(b, msg, sizeof(msg)) != SVC_OK) {
        colorPrint(CLR_ERR, "%s\n", msg);
        return;
    }
    colorPrint(CLR_OK, "%s\n", msg);
    printBillHeader(b);
    printBillItems(b);
}

void billManage(void)
{
    char msg[SVC_MSG_SIZE];
    int choice;

    if (!canAccess(g_currentUser.role, 4)) {
        colorPrint(CLR_ERR, "权限不足，您无权使用分摊规则与全员确认！\n");
        return;
    }
    if (svcCheckAllTimeouts(msg, sizeof(msg)) > 0)
        colorPrint(CLR_WARN, "%s\n", msg);

    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 分摊规则与全员确认（%s）========\n",
                   roleName(g_currentUser.role));
        colorPrint(CLR_ACCENT, "  1. 选择分摊模式      2. 录入成员电器明细\n");
        colorPrint(CLR_ACCENT, "  3. 自定义权重        4. 查看未确认名单与倒计时\n");
        colorPrint(CLR_ACCENT, "  5. 设定确认倒计时    6. 全员确认并核算账单\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        switch (choice) {
        case 1:  chooseMode(); break;
        case 2:  addAppliance(); break;
        case 3:  setCustomWeight(); break;
        case 4:  showUnconfirmed(); break;
        case 5:  setDeadline(); break;
        case 6:  calcAndShow(); break;
        case 0:  return;
        default: colorPrint(CLR_ERR, "无效选择，请重新输入。\n"); break;
        }
    }
}
