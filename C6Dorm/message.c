#include "dorm.h"

/* ========== 功能 10：消息中心与催促通知（控制台交互层） ==========
   所有消息读写与催促生成均由 svc.c 统一处理，与 Win32 界面共用。
   ============================================================ */

static void printMessageList(void)
{
    Message *p;
    int total = 0, unread = 0, urges = 0;

    colorPrint(CLR_LABEL, "  编号 | 状态 | 类型 | 发送人 | 时间 | 内容\n");
    colorPrint(CLR_DIM, "  ------------------------------------------------------------------------\n");
    for (p = g_messages; p; p = p->next) {
        char when[64];
        struct tm *lt;
        if (strcmp(p->toStuId, g_currentUser.stuId) != 0) continue;
        lt = p->createdAt ? localtime(&p->createdAt) : NULL;
        if (lt) strftime(when, sizeof(when), "%Y-%m-%d %H:%M", lt);
        else strcpy(when, "未知时间");
        colorPrint(p->read ? CLR_DIM : CLR_VALUE, "  %s | %s | %s | %s | %s | %s\n",
                   p->msgId, p->read ? "已读" : "未读",
                   msgTypeName(p->type), p->fromName, when, p->content);
        total++;
        if (!p->read) unread++;
        if (!p->read && p->type != MSG_NOTICE) urges++;
    }
    colorPrint(CLR_DIM, "  共 %d 条消息，未读 %d 条（其中催促 %d 条）。\n", total, unread, urges);
}

static void sendNoticeMenu(void)
{
    char toStuId[MAX_ID], content[MAX_MSG_TEXT], msg[SVC_MSG_SIZE];

    colorPrint(CLR_PROMPT, "请输入接收人学号：");
    readLine(toStuId, sizeof(toStuId));
    colorPrint(CLR_PROMPT, "请输入通知内容：");
    readLine(content, sizeof(content));
    colorPrint(svcSendNotice(toStuId, content, msg, sizeof(msg)) == SVC_OK ? CLR_OK : CLR_ERR,
               "%s\n", msg);
}

static void urgeConfirmMenu(void)
{
    char dormId[MAX_DORM], month[8], msg[SVC_MSG_SIZE];
    if (g_currentUser.role != ROLE_ADMIN) strcpy(dormId, g_currentUser.dormId);
    else dormId[0] = '\0';
    colorPrint(CLR_PROMPT, "请输入要催促的宿舍号：");
    readLine(dormId, sizeof(dormId));
    colorPrint(CLR_PROMPT, "账期月份 YYYYMM（留空取最近一期）：");
    readLine(month, sizeof(month));
    colorPrint(svcUrgeUnconfirmed(dormId, month, msg, sizeof(msg)) == SVC_OK ? CLR_OK : CLR_ERR,
               "%s\n", msg);
}

static void urgePayMenu(void)
{
    char dormId[MAX_DORM], msg[SVC_MSG_SIZE];
    if (g_currentUser.role != ROLE_ADMIN) strcpy(dormId, g_currentUser.dormId);
    else dormId[0] = '\0';
    colorPrint(CLR_PROMPT, "宿舍号（留空=权限范围内全部宿舍）：");
    readLine(dormId, sizeof(dormId));
    colorPrint(svcUrgeUnpaid(dormId, msg, sizeof(msg)) == SVC_OK ? CLR_OK : CLR_ERR,
               "%s\n", msg);
}

void messageManage(void)
{
    int choice;
    char msg[SVC_MSG_SIZE];
    int canSend = (g_currentUser.role != ROLE_MEMBER);

    for (;;) {
        int urges = svcCountUnreadUrge(g_currentUser.stuId);
        colorPrint(CLR_TITLE, "\n======== 消息中心与催促通知（%s）========\n",
                   roleName(g_currentUser.role));
        if (urges > 0)
            colorPrint(CLR_WARN, "  您有 %d 条未读催促消息，请及时处理。\n", urges);
        colorPrint(CLR_MENU, "  1. 查看我的消息\n");
        if (canSend) {
            colorPrint(CLR_MENU, "  2. 发送普通通知\n");
            colorPrint(CLR_MENU, "  3. 催促未确认成员\n");
            colorPrint(CLR_MENU, "  4. 催促未缴费成员\n");
        }
        colorPrint(CLR_MENU, "  5. 全部标记已读\n");
        colorPrint(CLR_MENU, "  6. 清空已读消息\n");
        colorPrint(CLR_DIM, "  0. 返回主菜单\n");
        choice = readInt("请选择功能编号：");
        if (choice == 0) return;
        switch (choice) {
        case 1:
            printMessageList();
            break;
        case 2:
            if (canSend) sendNoticeMenu();
            else colorPrint(CLR_ERR, "权限不足，仅管理员或宿舍长可以发送通知。\n");
            break;
        case 3:
            if (canSend) urgeConfirmMenu();
            else colorPrint(CLR_ERR, "权限不足，仅管理员或宿舍长可以发送催促。\n");
            break;
        case 4:
            if (canSend) urgePayMenu();
            else colorPrint(CLR_ERR, "权限不足，仅管理员或宿舍长可以发送催促。\n");
            break;
        case 5:
            svcMarkAllRead(g_currentUser.stuId, msg, sizeof(msg));
            colorPrint(CLR_OK, "%s\n", msg);
            break;
        case 6:
            svcClearReadMessages(g_currentUser.stuId, msg, sizeof(msg));
            colorPrint(CLR_OK, "%s\n", msg);
            break;
        default:
            colorPrint(CLR_ERR, "无效选择，请重新输入。\n");
            break;
        }
        pauseScreen();
    }
}
