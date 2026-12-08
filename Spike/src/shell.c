#include "shell.h"
#include "parser.h"
#include "command.h"
#include "config.h"
#include "logger.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>

/*
 * Set when SIGINT (Ctrl+C) is received.
 *
 * We deliberately do not terminate the program from the signal
 * handler. The shell checks this flag after input returns and
 * continues safely.
 */
static volatile sig_atomic_t shell_interrupted = 0;

/*
 * Handles Ctrl+C.
 *
 * Only a simple flag assignment is performed here because signal
 * handlers should avoid calling non-async-signal-safe functions
 * such as printf(), fprintf(), malloc(), etc.
 */
static void shell_signal_handler(int signal_number)
{
    (void)signal_number;
    shell_interrupted = 1;
}

/*
 * Installs the shell's SIGINT handler.
 *
 * Returns 0 on success and -1 on failure.
 */
static int shell_install_signal_handler(void)
{
    struct sigaction action;

    action.sa_handler = shell_signal_handler;

    if (sigemptyset(&action.sa_mask) != 0) {
        return -1;
    }

    action.sa_flags = 0;

    if (sigaction(SIGINT, &action, NULL) != 0) {
        return -1;
    }

    return 0;
}

/*
 * Restores the default SIGINT behavior.
 *
 * This is called when the shell exits so that the shell does not
 * permanently modify the signal behavior of the rest of the program.
 */
static void shell_restore_signal_handler(void)
{
    struct sigaction action;

    action.sa_handler = SIG_DFL;

    if (sigemptyset(&action.sa_mask) != 0) {
        return;
    }

    action.sa_flags = 0;

    (void)sigaction(SIGINT, &action, NULL);
}

/*
 * Displays the shell prompt.
 */
static void shell_print_prompt(void)
{
    fputs("spike> ", stdout);
    fflush(stdout);
}

/*
 * Displays the initial shell information.
 */
static void shell_print_welcome(void)
{
    printf("\n");
    printf("============================================\n");
    printf("          %s Operating System\n", SPIKE_NAME);
    printf("              Version %s\n", SPIKE_VERSION);
    printf("============================================\n");
    printf("Type 'help' to see available commands.\n");
    printf("Type 'exit' or 'quit' to shut down.\n");
    printf("\n");
}

/*
 * Runs the interactive shell.
 */
void shell_run(KernelContext *ctx)
{
    char line[MAX_CMD_LEN];

    /*
     * A valid kernel context is required because command handlers
     * operate on kernel-owned subsystems.
     */
    if (ctx == NULL) {
        fprintf(stderr,
                "spike: cannot start shell: invalid kernel context.\n");

        /*
         * logger_log() may not be initialized if kernel_boot()
         * failed very early, so do not assume the logger exists.
         */
        return;
    }

    /*
     * Install Ctrl+C handling.
     */
    if (shell_install_signal_handler() != 0) {
        fprintf(stderr,
                "spike: warning: failed to install SIGINT handler.\n");
        logger_log(LOG_WARN,
                   "Failed to install shell SIGINT handler.");
    }

    shell_print_welcome();

    logger_log(LOG_INFO, "Interactive shell started.");

    for (;;) {
        ParsedCommand command;
        CommandResult result;

        /*
         * Reset the interrupt flag before waiting for input.
         */
        shell_interrupted = 0;

        shell_print_prompt();

        /*
         * fgets() reads at most MAX_CMD_LEN - 1 characters and
         * always terminates the buffer when successful.
         */
        if (fgets(line, sizeof(line), stdin) == NULL) {

            /*
             * Ctrl+C may interrupt fgets().
             *
             * Depending on the platform/libc configuration, fgets()
             * can return NULL with the stream marked as interrupted.
             */
            if (shell_interrupted) {
                clearerr(stdin);

                putchar('\n');
                printf("Use 'exit' to shut down Spike.\n");

                continue;
            }

            /*
             * NULL without an interrupt means EOF or an input error.
             *
             * EOF normally happens when the user presses Ctrl+D
             * on Unix/macOS or when stdin is piped from a file.
             */
            if (feof(stdin)) {
                printf("\n");
                printf("End of input detected. Shutting down shell.\n");

                logger_log(LOG_INFO,
                           "Shell terminated because stdin reached EOF.");

                break;
            }

            /*
             * An actual input error occurred.
             */
            if (ferror(stdin)) {
                clearerr(stdin);

                fprintf(stderr,
                        "\nspike: input error occurred.\n");

                logger_log(LOG_ERROR,
                           "Shell input error occurred.");

                break;
            }

            /*
             * Defensive fallback. fgets() returning NULL without
             * any corresponding stream state should not normally
             * happen.
             */
            fprintf(stderr,
                    "\nspike: unable to read command input.\n");

            logger_log(LOG_ERROR,
                       "Unexpected NULL result from fgets().");

            break;
        }

        /*
         * If Ctrl+C arrived after fgets() returned, discard the
         * current input instead of executing it.
         */
        if (shell_interrupted) {
            printf("^C\n");
            clearerr(stdin);

            logger_log(LOG_INFO,
                       "Current shell input cancelled with Ctrl+C.");

            continue;
        }

        /*
         * parser_parse() owns the command buffer internally through
         * ParsedCommand.buffer and places argv pointers inside it.
         *
         * It returns -1 for blank/whitespace-only input.
         */
        if (parser_parse(line, &command) != 0) {
            continue;
        }

        /*
         * Dispatch the parsed command to command.c.
         *
         * shell.c deliberately does not know how "ps", "ls",
         * "mkdir", "kill", etc. are implemented. This keeps the
         * shell independent from individual OS subsystems.
         */
        result = command_dispatch(ctx, &command);

        /*
         * CMD_EXIT means the command requested normal shell
         * termination.
         */
        if (result == CMD_EXIT) {
            logger_log(LOG_INFO,
                       "Shell exit command received.");
            break;
        }

        /*
         * CMD_ERROR has already been handled by the command
         * dispatcher. The shell simply continues accepting commands.
         */
        if (result == CMD_ERROR) {
            continue;
        }

        /*
         * CMD_CONTINUE means the command completed normally and
         * the shell should display another prompt.
         */
    }

    /*
     * Restore normal SIGINT behavior before returning.
     */
    shell_restore_signal_handler();

    logger_log(LOG_INFO, "Interactive shell stopped.");

    printf("\n");
}