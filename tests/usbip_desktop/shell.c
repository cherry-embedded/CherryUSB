/* SPDX-License-Identifier: Apache-2.0 */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <conio.h>
#include <io.h>
#include <windows.h>
#else
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif
#include "shell.h"

#define PROMPT "cherryusb> "
#define HISTORY_SIZE 32

enum shell_key {
    KEY_UP = 256,
    KEY_DOWN,
    KEY_LEFT,
    KEY_RIGHT,
    KEY_HOME,
    KEY_END,
    KEY_DELETE,
};

static char g_history[HISTORY_SIZE][SHELL_LINE_SIZE];
static size_t g_count;

void shell_history(void)
{
    for (size_t i = 0; i < g_count; i++) {
        printf("%2u  %s\r\n", (unsigned int)i + 1, g_history[i]);
    }
}

static void remember(const char *line)
{
    if (!line[strspn(line, " \t")] || (g_count && !strcmp(line, g_history[g_count - 1]))) {
        return;
    }
    if (g_count == HISTORY_SIZE) {
        g_count--;
        memmove(g_history, g_history + 1, g_count * SHELL_LINE_SIZE);
    }
    strcpy(g_history[g_count++], line);
}

#ifdef _WIN32
static int read_key(void)
{
    int ch = _getch();

    if (ch != 0 && ch != 0xe0) {
        return ch;
    }
    switch (_getch()) {
        case 72: return KEY_UP;
        case 80: return KEY_DOWN;
        case 75: return KEY_LEFT;
        case 77: return KEY_RIGHT;
        case 71: return KEY_HOME;
        case 79: return KEY_END;
        case 83: return KEY_DELETE;
        default: return 0;
    }
}

static int columns(void)
{
    CONSOLE_SCREEN_BUFFER_INFO info;

    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        return info.srWindow.Right - info.srWindow.Left + 1;
    }
    return 80;
}
#else
static int escape_byte(void)
{
    struct pollfd input = { .fd = STDIN_FILENO, .events = POLLIN };

    return poll(&input, 1, 100) > 0 ? getchar() : EOF;
}

static int read_key(void)
{
    int ch = getchar();

    if (ch != 27) {
        return ch;
    }
    ch = escape_byte();
    if (ch != '[' && ch != 'O') {
        return 0;
    }
    ch = escape_byte();
    switch (ch) {
        case 'A': return KEY_UP;
        case 'B': return KEY_DOWN;
        case 'C': return KEY_RIGHT;
        case 'D': return KEY_LEFT;
        case 'H': return KEY_HOME;
        case 'F': return KEY_END;
        case '1':
        case '3':
        case '4':
            if (escape_byte() == '~') {
                return ch == '3' ? KEY_DELETE : (ch == '1' ? KEY_HOME : KEY_END);
            }
    }
    return 0;
}

static int columns(void)
{
    struct winsize size;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col) {
        return size.ws_col;
    }
    return 80;
}
#endif

static void redraw(const char *line, size_t pos, int *previous)
{
    int width = columns() - (int)sizeof(PROMPT);
    int start = width > 0 && pos >= (size_t)width ? (int)pos - width + 1 : 0;
    int length = (int)strlen(line + start);

    if (width > 0 && length > width) {
        length = width;
    }
    printf("\r" PROMPT "%.*s", length, line + start);
    for (int i = length; i < *previous; i++) {
        putchar(' ');
    }
    printf("\r" PROMPT "%.*s", (int)pos - start, line + start);
    *previous = length;
}

static void complete(char *line, size_t *pos)
{
    static const char *const commands[] = { "usbip", "lsusb", "help", "history", "exit", "quit", NULL };
    static const char *const subcommands[] = { "list", "attach", "detach", NULL };
    static const char *const options[] = { "-t", "-v", "-h", "-V", "-s", "-d", "--tree", "--verbose", "--help", "--version", NULL };
    const char *const *words = commands;
    const char *match = NULL;
    size_t start = strspn(line, " ");
    size_t end = start + strcspn(line + start, " ");
    size_t common = 0;
    int count = 0;

    if (*pos > end) {
        if (end - start == 5 && !strncmp(line + start, "usbip", 5)) {
            words = subcommands;
        } else if (end - start == 5 && !strncmp(line + start, "lsusb", 5)) {
            words = options;
        } else {
            return;
        }
        start = end + strspn(line + end, " ");
        end = start + strcspn(line + start, " ");
        while (*pos > end && words == options) {
            start = end + strspn(line + end, " ");
            end = start + strcspn(line + start, " ");
        }
    }
    if (*pos < start || *pos > end) {
        return;
    }
    size_t prefix = *pos - start;
    for (int i = 0; words[i]; i++) {
        if (strncmp(words[i], line + start, prefix)) {
            continue;
        }
        if (!count++) {
            match = words[i];
            common = strlen(match);
        } else {
            size_t j = 0;
            while (j < common && match[j] == words[i][j]) {
                j++;
            }
            common = j;
        }
    }
    if (!count) {
        return;
    }
    if (count > 1 && common == prefix) {
        printf("\r\n");
        for (int i = 0; words[i]; i++) {
            if (!strncmp(words[i], line + start, prefix)) {
                printf("%s  ", words[i]);
            }
        }
        printf("\r\n");
        return;
    }
    size_t space = count == 1 && !line[end];
    if (start + common + space + strlen(line + end) >= SHELL_LINE_SIZE) {
        return;
    }
    memmove(line + start + common + space, line + end, strlen(line + end) + 1);
    memcpy(line + start, match, common);
    *pos = start + common;
    if (space) {
        line[(*pos)++] = ' ';
    } else if (count == 1 && line[*pos] == ' ') {
        (*pos)++;
    }
}

static bool edit_line(char *line)
{
    char draft[SHELL_LINE_SIZE] = { 0 };
    size_t index = g_count;
    size_t pos = 0;
    int previous = 0;

    line[0] = '\0';
    for (;;) {
        int ch = read_key();
        size_t len = strlen(line);

        if (ch == EOF || (ch == 4 && !len) || ch == 26) {
            printf("\r\n");
            return false;
        }
        if (ch == '\r' || ch == '\n') {
            printf("\r\n");
            remember(line);
            return true;
        }
        if (ch == KEY_UP && index) {
            if (index == g_count) {
                strcpy(draft, line);
            }
            strcpy(line, g_history[--index]);
            pos = strlen(line);
        } else if (ch == KEY_DOWN && index < g_count) {
            index++;
            strcpy(line, index == g_count ? draft : g_history[index]);
            pos = strlen(line);
        } else if (ch == KEY_LEFT && pos) {
            pos--;
        } else if (ch == KEY_RIGHT && pos < len) {
            pos++;
        } else if (ch == KEY_HOME || ch == 1) {
            pos = 0;
        } else if (ch == KEY_END || ch == 5) {
            pos = len;
        } else if ((ch == 8 || ch == 127) && pos) {
            memmove(line + pos - 1, line + pos, len - pos + 1);
            pos--;
        } else if ((ch == KEY_DELETE || ch == 4) && pos < len) {
            memmove(line + pos, line + pos + 1, len - pos);
        } else if (ch == '\t') {
            complete(line, &pos);
        } else if (ch == 21 || ch == 3) {
            pos = 0;
            line[0] = '\0';
            index = g_count;
        } else if (ch >= 32 && ch < 127 && len < SHELL_LINE_SIZE - 1) {
            memmove(line + pos + 1, line + pos, len - pos + 1);
            line[pos++] = (char)ch;
        }
        redraw(line, pos, &previous);
    }
}

bool shell_readline(char *line)
{
    printf(PROMPT);
#ifdef _WIN32
    if (_isatty(_fileno(stdin)) && _isatty(_fileno(stdout))) {
        return edit_line(line);
    }
#else
    struct termios saved;
    if (isatty(STDOUT_FILENO) && tcgetattr(STDIN_FILENO, &saved) == 0) {
        struct termios mode = saved;
        mode.c_lflag &= ~(ICANON | ECHO | ISIG);
        mode.c_cc[VMIN] = 1;
        mode.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) == 0) {
            bool ok = edit_line(line);
            tcsetattr(STDIN_FILENO, TCSANOW, &saved);
            return ok;
        }
    }
#endif
    if (!fgets(line, SHELL_LINE_SIZE, stdin)) {
        return false;
    }
    if (!strchr(line, '\n') && !feof(stdin)) {
        int ch;
        do {
            ch = getchar();
        } while (ch != '\n' && ch != EOF);
        printf("Command too long\r\n");
        line[0] = '\0';
    }
    line[strcspn(line, "\r\n")] = '\0';
    remember(line);
    return true;
}
