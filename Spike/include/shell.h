#ifndef SPIKE_SHELL_H
#define SPIKE_SHELL_H

#include "kernel.h"

/*
 * Runs the interactive Spike shell.
 *
 * The shell:
 *   1. Displays the prompt.
 *   2. Reads a command from stdin.
 *   3. Parses the command using parser.c.
 *   4. Sends the parsed command to command.c.
 *   5. Continues until the user enters "exit"/"quit"
 *      or stdin reaches EOF.
 *
 * The KernelContext is owned by kernel.c/main.c and is only
 * borrowed by the shell.
 */
void shell_run(KernelContext *ctx);

#endif /* SPIKE_SHELL_H */