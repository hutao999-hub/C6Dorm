#include "dorm.h"
#include "ui.h"

int main(void)
{
    int choice;
    int i;
    char modeBuf[16];

    initConsole();
    if (loadAll() != 0) {
        colorPrint(CLR_ERR, "数据加载失败！\n");
        pauseScreen();
        return 1;
    }

    colorPrint(CLR_TITLE, "========================================\n");
    colorPrint(CLR_TITLE, "   C6 宿舍水电费平摊与账单系统 v3.7\n");
    colorPrint(CLR_TITLE, "========================================\n");
    colorPrint(CLR_PROMPT, "请选择运行模式：1. 控制台模式   2. 图形界面模式（直接回车默认）\n");
    colorPrint(CLR_PROMPT, "请输入 1 或 2：");
    fflush(stdout);
    readLine(modeBuf, sizeof(modeBuf));
    if (modeBuf[0] != '1') {
        /* 图形模式：保留 -mconsole 工程类型，隐藏控制台窗口，避免 WinMain 链接问题 */
        HWND con = GetConsoleWindow();
        if (con != NULL) ShowWindow(con, SW_HIDE);
        return uiRun();
    }

    if (!login()) {
        colorPrint(CLR_ERR, "\n连续三次登录失败，程序退出。\n");
        freeAll();
        pauseScreen();
        return 1;
    }

    colorPrint(CLR_OK, "\n登录成功：%s（%s），身份：%s，宿舍：%s\n",
               g_currentUser.name, g_currentUser.stuId,
               roleName(g_currentUser.role), g_currentUser.dormId);

    {
        char msg[SVC_MSG_SIZE];
        if (svcCheckAllTimeouts(msg, sizeof(msg)) > 0)
            colorPrint(CLR_WARN, "%s\n", msg);
    }

    {
        int urges = svcCountUnreadUrge(g_currentUser.stuId);
        if (urges > 0) {
            char udetail[4096];
            int ucnt = 0;
            colorPrint(CLR_WARN, "\n【催促提醒】您有 %d 条未读催促消息：\n", urges);
            svcCollectUnreadUrges(g_currentUser.stuId, udetail, sizeof(udetail), &ucnt);
            colorPrint(CLR_WARN, "%s", udetail);
            svcMarkUrgeRead(g_currentUser.stuId, NULL, 0);
        }
    }

    for (;;) {
        colorPrint(CLR_MENU, "\n-------- 功能菜单（%s）--------\n", roleName(g_currentUser.role));
        for (i = 1; i <= 10; i++) {
            if (canAccess(g_currentUser.role, i)) {
                colorPrint(CLR_ACCENT, "  %d. ", i);
                colorPrint(CLR_LABEL, "%s\n", funcName(i));
            }
        }
        colorPrint(CLR_DIM, "  0. 退出系统\n");

        choice = readInt("请选择功能编号：");
        if (choice == 0) break;
        if (!canAccess(g_currentUser.role, choice)) {
            colorPrint(CLR_ERR, "权限不足，您无权使用该功能！\n");
            pauseScreen();
            continue;
        }
        switch (choice) {
        case 1:  memberManage(); break;
        case 2:  readingManage(); break;
        case 3:  priceManage(); break;
        case 4:  billManage(); break;
        case 5:  reportManage(choice); break;
        case 6:  reportManage(choice); break;
        case 7:  reportManage(choice); break;
        case 8:  reportManage(choice); break;
        case 9:  reportManage(choice); break;
        case 10: messageManage(); break;
        default: break;
        }
        pauseScreen();
    }

    saveAll();
    freeAll();
    colorPrint(CLR_OK, "数据已保存，再见！\n");
    return 0;
}
