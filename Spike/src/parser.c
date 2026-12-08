/*
 * ============================================================
 * File    : parser.c
 * Project : Spike OS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Shell command-line parser for Spike.
 *
 * Features:
 *   - Whitespace-separated arguments
 *   - Multiple spaces/tabs
 *   - Single-quoted arguments
 *   - Double-quoted arguments
 *   - Escaped characters using '\'
 *   - Arguments containing spaces
 *   - Empty quoted arguments
 *   - Command-length validation
 *   - Argument-count validation
 *   - Unterminated-quote detection
 *   - Dangling-escape detection
 *
 * Memory model:
 *   No dynamic memory allocation is used.
 *   argv[] points directly into ParsedCommand.buffer.
 * ============================================================
 */

#include "parser.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>


/* ============================================================
 * Internal Types
 * ============================================================ */

typedef enum
{
    STATE_NORMAL,
    STATE_SINGLE_QUOTE,
    STATE_DOUBLE_QUOTE

} ParserState;


/* ============================================================
 * Internal Functions
 * ============================================================ */

/*
 * Check whether a character is whitespace.
 */
static int is_parser_whitespace(char c)
{
    return isspace((unsigned char)c) != 0;
}


/*
 * Start a new argument.
 *
 * argv[] points directly into buffer[].
 */
static int start_argument(ParsedCommand *cmd,
                          size_t write_pos)
{
    if (cmd->argc >= MAX_CMD_ARGS)
    {
        return 0;
    }

    cmd->argv[cmd->argc] = &cmd->buffer[write_pos];
    cmd->argc++;

    return 1;
}


/* ============================================================
 * Public Functions
 * ============================================================ */

/*
 * Reset a ParsedCommand structure.
 */
void parser_reset(ParsedCommand *cmd)
{
    if (cmd == NULL)
    {
        return;
    }

    cmd->argc = 0;

    for (int i = 0; i < MAX_CMD_ARGS; ++i)
    {
        cmd->argv[i] = NULL;
    }

    cmd->buffer[0] = '\0';
}


/*
 * Parse one shell command line.
 *
 * Example:
 *
 *     write "my file.txt" "Hello World"
 *
 * becomes:
 *
 *     argc    = 3
 *     argv[0] = "write"
 *     argv[1] = "my file.txt"
 *     argv[2] = "Hello World"
 */
ParserResult parser_parse(const char *line,
                          ParsedCommand *out)
{
    size_t input_length;
    size_t read_pos = 0;
    size_t write_pos = 0;

    ParserState state = STATE_NORMAL;

    int argument_started = 0;
    int escaped = 0;


    /*
     * --------------------------------------------------------
     * Validate parameters
     * --------------------------------------------------------
     */

    if (line == NULL || out == NULL)
    {
        return PARSER_INVALID_ARGUMENT;
    }


    /*
     * Always start with an empty ParsedCommand.
     */
    parser_reset(out);


    /*
     * --------------------------------------------------------
     * Check input length
     * --------------------------------------------------------
     *
     * MAX_CMD_LEN includes the terminating '\0'.
     */
    input_length = strlen(line);

    if (input_length >= MAX_CMD_LEN)
    {
        return PARSER_TOO_LONG;
    }


    /*
     * Copy the caller's input into our own buffer.
     *
     * The original input is never modified.
     */
    memcpy(out->buffer,
           line,
           input_length + 1);


    /*
     * --------------------------------------------------------
     * Main parsing loop
     * --------------------------------------------------------
     */
    while (out->buffer[read_pos] != '\0')
    {
        char current = out->buffer[read_pos];


        /*
         * ----------------------------------------------------
         * Escape processing
         * ----------------------------------------------------
         *
         * Backslash causes the next character to be copied
         * literally.
         *
         * Example:
         *
         *     hello\ world
         *
         * becomes:
         *
         *     hello world
         */
        if (escaped)
        {
            /*
             * There should always be a character after '\'.
             */
            if (current == '\0')
            {
                parser_reset(out);
                return PARSER_DANGLING_ESCAPE;
            }

            out->buffer[write_pos++] = current;

            escaped = 0;
            read_pos++;

            continue;
        }


        /*
         * Backslash starts an escape sequence.
         *
         * Backslash is treated literally inside single quotes.
         */
        if (current == '\\' &&
            state != STATE_SINGLE_QUOTE)
        {
            /*
             * If this is the first character of an argument,
             * register the argument now.
             */
            if (!argument_started)
            {
                if (!start_argument(out, write_pos))
                {
                    parser_reset(out);
                    return PARSER_TOO_MANY_ARGS;
                }

                argument_started = 1;
            }

            escaped = 1;
            read_pos++;

            continue;
        }


        /*
         * ----------------------------------------------------
         * NORMAL state
         * ----------------------------------------------------
         */
        if (state == STATE_NORMAL)
        {
            /*
             * Whitespace separates arguments.
             */
            if (is_parser_whitespace(current))
            {
                if (argument_started)
                {
                    /*
                     * Terminate the current argument.
                     */
                    out->buffer[write_pos++] = '\0';

                    argument_started = 0;
                }

                read_pos++;

                /*
                 * Skip consecutive whitespace.
                 */
                while (out->buffer[read_pos] != '\0' &&
                       is_parser_whitespace(
                           out->buffer[read_pos]))
                {
                    read_pos++;
                }

                continue;
            }


            /*
             * ------------------------------------------------
             * Single quote
             * ------------------------------------------------
             *
             * The quote itself is removed.
             */
            if (current == '\'')
            {
                if (!argument_started)
                {
                    if (!start_argument(out, write_pos))
                    {
                        parser_reset(out);
                        return PARSER_TOO_MANY_ARGS;
                    }

                    argument_started = 1;
                }

                state = STATE_SINGLE_QUOTE;

                read_pos++;

                continue;
            }


            /*
             * ------------------------------------------------
             * Double quote
             * ------------------------------------------------
             *
             * The quote itself is removed.
             */
            if (current == '"')
            {
                if (!argument_started)
                {
                    if (!start_argument(out, write_pos))
                    {
                        parser_reset(out);
                        return PARSER_TOO_MANY_ARGS;
                    }

                    argument_started = 1;
                }

                state = STATE_DOUBLE_QUOTE;

                read_pos++;

                continue;
            }


            /*
             * ------------------------------------------------
             * Ordinary character
             * ------------------------------------------------
             */
            if (!argument_started)
            {
                if (!start_argument(out, write_pos))
                {
                    parser_reset(out);
                    return PARSER_TOO_MANY_ARGS;
                }

                argument_started = 1;
            }

            out->buffer[write_pos++] = current;

            read_pos++;

            continue;
        }


        /*
         * ----------------------------------------------------
         * SINGLE QUOTE state
         * ----------------------------------------------------
         *
         * Everything inside single quotes is treated literally.
         *
         * Example:
         *
         *     'hello world'
         *
         * becomes:
         *
         *     hello world
         */
        if (state == STATE_SINGLE_QUOTE)
        {
            /*
             * Closing single quote.
             */
            if (current == '\'')
            {
                state = STATE_NORMAL;

                read_pos++;

                continue;
            }

            /*
             * Copy everything else literally.
             */
            out->buffer[write_pos++] = current;

            read_pos++;

            continue;
        }


        /*
         * ----------------------------------------------------
         * DOUBLE QUOTE state
         * ----------------------------------------------------
         */
        if (state == STATE_DOUBLE_QUOTE)
        {
            /*
             * Closing double quote.
             */
            if (current == '"')
            {
                state = STATE_NORMAL;

                read_pos++;

                continue;
            }

            /*
             * Ordinary characters are copied.
             *
             * Escaped characters were already handled by the
             * escape-processing block above.
             */
            out->buffer[write_pos++] = current;

            read_pos++;

            continue;
        }
    }


    /*
     * --------------------------------------------------------
     * Validate final parser state
     * --------------------------------------------------------
     */

    /*
     * Command ended with a backslash.
     */
    if (escaped)
    {
        parser_reset(out);

        return PARSER_DANGLING_ESCAPE;
    }


    /*
     * Command ended while inside quotes.
     */
    if (state == STATE_SINGLE_QUOTE ||
        state == STATE_DOUBLE_QUOTE)
    {
        parser_reset(out);

        return PARSER_UNTERMINATED_QUOTE;
    }


    /*
     * --------------------------------------------------------
     * Terminate final argument
     * --------------------------------------------------------
     */
    if (argument_started)
    {
        out->buffer[write_pos++] = '\0';
    }


    /*
     * Empty or whitespace-only command.
     */
    if (out->argc == 0)
    {
        parser_reset(out);

        return PARSER_EMPTY;
    }


    /*
     * Defensive bounds check.
     */
    if (write_pos >= MAX_CMD_LEN)
    {
        parser_reset(out);

        return PARSER_TOO_LONG;
    }


    /*
     * Ensure the final buffer is terminated.
     */
    out->buffer[write_pos] = '\0';


    return PARSER_OK;
}


/*
 * Convert parser result to a readable message.
 */
const char *parser_result_string(ParserResult result)
{
    switch (result)
    {
        case PARSER_OK:
            return "success";

        case PARSER_EMPTY:
            return "empty command";

        case PARSER_INVALID_ARGUMENT:
            return "invalid parser argument";

        case PARSER_TOO_LONG:
            return "command is too long";

        case PARSER_TOO_MANY_ARGS:
            return "too many command arguments";

        case PARSER_UNTERMINATED_QUOTE:
            return "unterminated quote";

        case PARSER_DANGLING_ESCAPE:
            return "dangling escape character";

        default:
            return "unknown parser result";
    }
}


/*
 * Print a ParsedCommand for debugging/testing.
 */
void parser_debug(const ParsedCommand *cmd)
{
    if (cmd == NULL)
    {
        printf("Parser: NULL command\n");
        return;
    }

    printf("\n");
    printf("Parsed Command\n");
    printf("-----------------------------\n");
    printf("argc = %d\n", cmd->argc);

    for (int i = 0; i < cmd->argc; ++i)
    {
        printf("argv[%d] = \"%s\"\n",
               i,
               cmd->argv[i] != NULL
                   ? cmd->argv[i]
                   : "(null)");
    }

    printf("-----------------------------\n");
}