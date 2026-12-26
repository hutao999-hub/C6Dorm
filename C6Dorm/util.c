#include "dorm.h"
#include <ctype.h>
#include <stdarg.h>

void initConsole(void)
{
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
    system("title C6 Dorm Utility Bill System");
    resetColor();
}

static WORD colorAttr(ConsoleColor c)
{
    switch (c) {
    case CLR_TITLE:  return FOREGROUND_INTENSITY | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case CLR_MENU:   return FOREGROUND_INTENSITY | FOREGROUND_BLUE;
    case CLR_LABEL:  return FOREGROUND_GREEN | FOREGROUND_BLUE;
    case CLR_VALUE:  return FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    case CLR_PROMPT: return FOREGROUND_RED | FOREGROUND_BLUE;
    case CLR_OK:     return FOREGROUND_INTENSITY | FOREGROUND_GREEN;
    case CLR_WARN:   return FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_GREEN;
    case CLR_ERR:    return FOREGROUND_INTENSITY | FOREGROUND_RED;
    case CLR_DIM:    return FOREGROUND_RED | FOREGROUND_GREEN;
    case CLR_ACCENT: return FOREGROUND_INTENSITY | FOREGROUND_RED | FOREGROUND_BLUE;
    default:         return FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
    }
}

void setColor(ConsoleColor c)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h != INVALID_HANDLE_VALUE)
        SetConsoleTextAttribute(h, colorAttr(c));
}

void resetColor(void)
{
    setColor(CLR_NORMAL);
}

void colorPrint(ConsoleColor c, const char *fmt, ...)
{
    va_list ap;
    setColor(c);
    va_start(ap, fmt);
    vfprintf(stdout, fmt, ap);
    va_end(ap);
    resetColor();
}

char *trim(char *s)
{
    int len;
    if (s == NULL) return NULL;
    while (*s && isspace((unsigned char)*s)) s++;
    len = (int)strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) {
        s[len - 1] = '\0';
        len--;
    }
    return s;
}

void readLine(char *buf, int size)
{
    int len;
    int ch;
    if (size <= 0) return;
    if (fgets(buf, size, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }
    len = (int)strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else if (len == size - 1) {
        while ((ch = getchar()) != '\n' && ch != EOF) { }
    }
    trim(buf);
}

int readInt(const char *prompt)
{
    char buf[64];
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    return atoi(buf);
}

double readDouble(const char *prompt)
{
    char buf[64];
    colorPrint(CLR_PROMPT, "%s", prompt);
    fflush(stdout);
    readLine(buf, sizeof(buf));
    return atof(buf);
}

void printMoney(int cents)
{
    int neg = 0;
    if (cents < 0) {
        neg = 1;
        cents = -cents;
    }
    printf("%s%d.%02d", neg ? "-" : "", cents / 100, cents % 100);
}

int confirmYesNo(const char *prompt)
{
    char buf[16];
    colorPrint(CLR_PROMPT, "%s", prompt);
    colorPrint(CLR_WARN, " (Y/N)：");
    fflush(stdout);
    readLine(buf, sizeof(buf));
    return (buf[0] == 'Y' || buf[0] == 'y') ? 1 : 0;
}

void pauseScreen(void)
{
    char buf[8];
    colorPrint(CLR_DIM, "\n按回车键继续...");
    fflush(stdout);
    readLine(buf, sizeof(buf));
}

char *roleName(Role r)
{
    switch (r) {
    case ROLE_ADMIN:  return "管理员";
    case ROLE_LEADER: return "宿舍长";
    default:          return "普通学生";
    }
}
