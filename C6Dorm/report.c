#include "dorm.h"

/* ========== 功能 5-9：账单查询、缴费、导出、提醒与趋势 ==========
   纯业务（缴费、导出文本、提醒、趋势汇总）集中在 svc.c。
   ============================================================ */

static void promptDorm(char *dormId)
{
    if (g_currentUser.role != ROLE_ADMIN)
        strcpy(dormId, g_currentUser.dormId);
    else
        dormId[0] = '\0';
    colorPrint(CLR_PROMPT, "宿舍号（留空查看权限范围内全部宿舍）：");
    readLine(dormId, sizeof(dormId));
    if (dormId[0] == '\0' && g_currentUser.role != ROLE_ADMIN)
        strcpy(dormId, g_currentUser.dormId);
}

static void promptMonth(char *month)
{
    colorPrint(CLR_PROMPT, "账期月份 YYYYMM（留空不限）：");
    readLine(month, sizeof(month));
    if (month[0] != '\0' && !isValidMonth(month)) {
        colorPrint(CLR_ERR, "月份格式应为 YYYYMM。\n");
        month[0] = '\0';
    }
}

static void printBillList(const char *dormId, const char *month)
{
    Bill *b;
    BillItem *it;
    int count = 0, paidCount = 0, activeCount = 0;

    colorPrint(CLR_LABEL, "  账单编号 | 宿舍 | 账期 | 模式 | 合计(元) | 确认 | 缴费进度\n");
    colorPrint(CLR_DIM, "  ------------------------------------------------------------------------\n");
    for (b = g_bills; b; b = b->next) {
        if (!inScope(&g_currentUser, b->dormId)) continue;
        if (dormId[0] != '\0' && strcmp(b->dormId, dormId) != 0) continue;
        if (month[0] != '\0' && strcmp(b->period, month) != 0) continue;
        paidCount = 0;
        activeCount = 0;
        for (it = b->items; it; it = it->next) {
            if (!it->active) continue;
            activeCount++;
            if (it->paid) paidCount++;
        }
        colorPrint(CLR_NORMAL, "  %s | %s | %s | %s | ",
                   b->billId, b->dormId, b->period, modeName(b->mode));
        if (b->totalCents > 0) printMoney(b->totalCents);
        else colorPrint(CLR_DIM, "未核算");
        colorPrint(b->allConfirmed ? CLR_OK : CLR_WARN, " | %s | %d/%d\n",
                   b->allConfirmed ? (b->autoConfirmed ? "自动确认" : "已全员确认") : "待确认",
                   paidCount, activeCount);
        count++;
    }
    colorPrint(CLR_DIM, "  共 %d 期账单。\n", count);
}

static void printPaymentTable(const Bill *b)
{
    BillItem *it;
    int unpaid = 0;
    colorPrint(CLR_LABEL, "  学号 | 姓名 | 应付(元) | 缴费状态 | 方式 | 备注\n");
    colorPrint(CLR_DIM, "  ------------------------------------------------------------\n");
    for (it = b->items; it; it = it->next) {
        if (!it->active) continue;
        colorPrint(CLR_NORMAL, "  %s | %s | ", it->stuId, it->name);
        if (b->totalCents > 0) printMoney(it->payCents);
        else colorPrint(CLR_DIM, "未核算");
        colorPrint(it->paid ? CLR_OK : CLR_WARN, " | %s | %s | %s\n",
                   it->paid ? "已缴" : "未缴",
                   it->payMethod[0] ? it->payMethod : "-",
                   it->remark[0] ? it->remark : "-");
        if (!it->paid && b->totalCents > 0) unpaid++;
    }
    colorPrint(CLR_DIM, "  未缴 %d 人。\n", unpaid);
}

/* ========== 功能 5：账单记录与历史查询（含学生确认入口） ========== */

static void func5(void)
{
    int choice;
    char dormId[MAX_DORM];
    char month[8];
    char billId[24];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    Bill *b;
    BillItem *it;

    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 账单记录与历史查询（%s）========\n",
                   roleName(g_currentUser.role));
        colorPrint(CLR_ACCENT, "  1. 查看本期账单明细与确认  2. 历史账单查询\n");
        colorPrint(CLR_ACCENT, "  3. 查看指定账单分户明细\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        if (choice == 0) return;
        if (choice == 1) {
            promptDorm(dormId);
            if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
                colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
                continue;
            }
            colorPrint(CLR_PROMPT, "账期月份 YYYYMM：");
            readLine(month, sizeof(month));
            if (!isValidMonth(month)) {
                colorPrint(CLR_ERR, "月份格式应为 YYYYMM。\n");
                continue;
            }
            if (svcCheckAllTimeouts(msg, sizeof(msg)) > 0)
                colorPrint(CLR_WARN, "%s\n", msg);
            b = findBill(dormId, month);
            if (b == NULL) {
                colorPrint(CLR_WARN, "该宿舍该月尚未发起分摊确认（宿舍长可在功能 4 发起）。\n");
                continue;
            }
            colorPrint(CLR_TITLE, "\n----- 本期账单明细 -----\n");
            printBillHeader(b);
            printBillItems(b);
            it = findBillItem(b, g_currentUser.stuId);
            if (it != NULL && it->active && !it->confirmed) {
                colorPrint(CLR_WARN, "您（%s %s）尚未确认本期账单，是否确认？(Y 确认 / N 返回)：",
                           g_currentUser.stuId, g_currentUser.name);
                readLine(ans, sizeof(ans));
                if (ans[0] == 'Y' || ans[0] == 'y') {
                    int rc = svcConfirmBill(b->billId, g_currentUser.stuId, msg, sizeof(msg));
                    colorPrint(rc == SVC_OK ? CLR_OK : CLR_ERR, "%s\n", msg);
                }
            }
        } else if (choice == 2) {
            promptDorm(dormId);
            if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
                colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
                continue;
            }
            promptMonth(month);
            colorPrint(CLR_TITLE, "\n----- 历史账单列表 -----\n");
            printBillList(dormId, month);
        } else if (choice == 3) {
            colorPrint(CLR_PROMPT, "请输入账单编号：");
            readLine(billId, sizeof(billId));
            b = findBillById(billId);
            if (b == NULL || !inScope(&g_currentUser, b->dormId)) {
                colorPrint(CLR_ERR, "未找到该账单或无权查看！\n");
                continue;
            }
            printBillHeader(b);
            printBillItems(b);
        } else {
            colorPrint(CLR_ERR, "无效选择，请重新输入。\n");
        }
    }
}

/* ========== 功能 6：缴费状态管理 ========== */

static void func6(void)
{
    int choice, paid, rc;
    char dormId[MAX_DORM];
    char month[8];
    char billId[24];
    char stuId[MAX_ID];
    char payMethod[24];
    char remark[64];
    char ans[16];
    char msg[SVC_MSG_SIZE];
    Bill *b;
    BillItem *it;

    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 缴费状态管理（%s）========\n",
                   roleName(g_currentUser.role));
        colorPrint(CLR_ACCENT, "  1. 查看缴费状态      2. 标记缴费 / 撤销缴费\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        if (choice == 0) return;
        if (choice == 1) {
            promptDorm(dormId);
            if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
                colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
                continue;
            }
            promptMonth(month);
            for (b = g_bills; b; b = b->next) {
                if (!inScope(&g_currentUser, b->dormId)) continue;
                if (dormId[0] != '\0' && strcmp(b->dormId, dormId) != 0) continue;
                if (month[0] != '\0' && strcmp(b->period, month) != 0) continue;
                colorPrint(CLR_LABEL, "\n账单 %s（%s，%s）：\n", b->billId, b->dormId, b->period);
                printPaymentTable(b);
            }
        } else if (choice == 2) {
            colorPrint(CLR_PROMPT, "请输入账单编号：");
            readLine(billId, sizeof(billId));
            b = findBillById(billId);
            if (b == NULL || !inScope(&g_currentUser, b->dormId)) {
                colorPrint(CLR_ERR, "未找到该账单或无权操作！\n");
                continue;
            }
            printPaymentTable(b);
            colorPrint(CLR_PROMPT, "请输入成员学号：");
            readLine(stuId, sizeof(stuId));
            it = findBillItem(b, stuId);
            if (it == NULL || !it->active) {
                colorPrint(CLR_ERR, "该学号不是本期在宿分摊成员。\n");
                continue;
            }
            for (;;) {
                colorPrint(CLR_MENU, "\n--- 修改缴费状态（填完回显后确认）---\n");
                if (readInt("设为 1 已缴 / 2 未缴：") == 1) paid = 1;
                else paid = 0;
                strcpy(payMethod, PAY_WECHAT);
                remark[0] = '\0';
                if (paid) {
                    colorPrint(CLR_PROMPT, "缴费方式（微信/支付宝/银行，留空默认微信）：");
                    readLine(payMethod, sizeof(payMethod));
                    if (payMethod[0] == '\0') strcpy(payMethod, PAY_WECHAT);
                    colorPrint(CLR_PROMPT, "备注（扫码付款可填单号/收款人，留空则无）：");
                    readLine(remark, sizeof(remark));
                }
                colorPrint(CLR_LABEL, "\n请核对：%s（%s）账单 %s 缴费状态设为【%s】",
                           it->name, it->stuId, b->billId, paid ? "已缴" : "未缴");
                if (paid) colorPrint(CLR_LABEL, "，方式【%s】，备注【%s】", payMethod, remark);
                colorPrint(CLR_LABEL, "\n");
                colorPrint(CLR_WARN, "是否正确？(Y 保存 / N 重填 / Q 取消)：");
                readLine(ans, sizeof(ans));
                if (ans[0] == 'Q' || ans[0] == 'q') break;
                if (ans[0] != 'Y' && ans[0] != 'y') continue;
                rc = svcSetPaid(b->billId, it->stuId, paid, payMethod, remark, msg, sizeof(msg));
                colorPrint(rc == SVC_OK ? CLR_OK : CLR_ERR, "%s\n", msg);
                break;
            }
        } else {
            colorPrint(CLR_ERR, "无效选择，请重新输入。\n");
        }
    }
}

/* ========== 功能 7：账单导出与对账展示 ========== */

static void func7(void)
{
    int choice;
    char billId[24];
    char msg[SVC_MSG_SIZE];
    char text[4096];
    Bill *b;
    BillItem *it;
    long long sumPay = 0;
    int rc;

    for (;;) {
        colorPrint(CLR_TITLE, "\n======== 账单导出与对账展示（%s）========\n",
                   roleName(g_currentUser.role));
        colorPrint(CLR_ACCENT, "  1. 对账展示      2. 导出账单文本（bill_export.txt）\n");
        colorPrint(CLR_DIM, "  0. 返回上级菜单\n");
        choice = readInt("请选择子功能：");
        if (choice == 0) return;
        if (choice != 1 && choice != 2) {
            colorPrint(CLR_ERR, "无效选择，请重新输入。\n");
            continue;
        }
        colorPrint(CLR_PROMPT, "请输入账单编号：");
        readLine(billId, sizeof(billId));
        b = findBillById(billId);
        if (b == NULL || !inScope(&g_currentUser, b->dormId)) {
            colorPrint(CLR_ERR, "未找到该账单或无权操作！\n");
            continue;
        }
        rc = svcExportBill(b->billId, text, sizeof(text), msg, sizeof(msg));
        if (rc != SVC_OK) {
            colorPrint(CLR_ERR, "%s\n", msg);
            continue;
        }
        if (choice == 1) {
            colorPrint(CLR_TITLE, "\n----- 对账展示 -----\n");
            printBillHeader(b);
            printBillItems(b);
            for (it = b->items; it; it = it->next)
                if (it->active) sumPay += it->payCents;
            colorPrint(sumPay == b->totalCents ? CLR_OK : CLR_ERR,
                       "  对账校验：Σ应付 %lld 分，账单总额 %d 分，%s\n",
                       sumPay, b->totalCents,
                       sumPay == b->totalCents ? "分毫不差" : "存在差异");
        } else {
            colorPrint(CLR_OK, "%s\n", msg);
            colorPrint(CLR_LABEL, "\n----- 导出文本（可直接发宿舍群）-----\n");
            colorPrint(CLR_NORMAL, "%s", text);
            if (svcWriteTextFile("bill_export.txt", text) == SVC_OK)
                colorPrint(CLR_OK, "已写入 bill_export.txt。\n");
            else
                colorPrint(CLR_ERR, "写入 bill_export.txt 失败！\n");
        }
    }
}

/* ========== 功能 8：欠费提醒 ========== */

static void func8(void)
{
    char dormId[MAX_DORM];
    char text[4096];
    int count = 0;

    promptDorm(dormId);
    if (dormId[0] != '\0' && !inScope(&g_currentUser, dormId)) {
        colorPrint(CLR_ERR, "无权查看该宿舍数据！\n");
        return;
    }
    svcBuildReminder(dormId, text, sizeof(text), &count);
    colorPrint(CLR_TITLE, "\n----- 欠费提醒清单 -----\n");
    colorPrint(count > 0 ? CLR_WARN : CLR_OK, "%s", text);
    colorPrint(CLR_OK, "提醒清单已写入 reminder.txt（共 %d 笔欠费）。\n", count);
}

/* ========== 功能 9：每月水电趋势统计 ========== */

static void func9(void)
{
    char text[4096];
    char csv[4096];
    int months;

    months = svcBuildTrend(text, sizeof(text), csv, sizeof(csv));
    colorPrint(CLR_TITLE, "\n----- 每月水电趋势统计 -----\n");
    colorPrint(CLR_NORMAL, "%s", text);
    colorPrint(CLR_OK, "趋势数据已写入 trend.csv（共 %d 个月）。\n", months);
}

void reportManage(int funcId)
{
    char msg[SVC_MSG_SIZE];

    if (!canAccess(g_currentUser.role, funcId)) {
        colorPrint(CLR_ERR, "权限不足，您无权使用该功能！\n");
        return;
    }
    if (svcCheckAllTimeouts(msg, sizeof(msg)) > 0)
        colorPrint(CLR_WARN, "%s\n", msg);
    switch (funcId) {
    case 5:  func5(); break;
    case 6:  func6(); break;
    case 7:  func7(); break;
    case 8:  func8(); break;
    case 9:  func9(); break;
    default: break;
    }
}
