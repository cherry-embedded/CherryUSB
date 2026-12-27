/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DESKTOP_SHELL_H
#define DESKTOP_SHELL_H

#include <stdbool.h>

#define SHELL_LINE_SIZE 256

bool shell_readline(char *line);
void shell_history(void);

#endif
