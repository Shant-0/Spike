#ifndef SPIKE_PARSER_H
#define SPIKE_PARSER_H

#include "config.h"

/*
 * Result codes returned by parser_parse().
 */
typedef enum
{
    PARSER_OK = 0,

    /* Empty or whitespace-only input. */
    PARSER_EMPTY = 1,

    /* Invalid function arguments. */
    PARSER_INVALID_ARGUMENT = -1,

    /* Input command is longer than MAX_CMD_LEN - 1. */
    PARSER_TOO_LONG = -2,

    /* More than MAX_CMD_ARGS arguments were supplied. */
    PARSER_TOO_MANY_ARGS = -3,

    /* Single or double quote was not closed. */
    PARSER_UNTERMINATED_QUOTE = -4,

    /* Backslash appeared at the end of the command. */
    PARSER_DANGLING_ESCAPE = -5

} ParserResult;


/*
 * Parsed representation of one shell command.
 *
 * Example:
 *
 *     write "my file.txt" "Hello World"
 *
 * produces:
 *
 *     argc    = 3
 *     argv[0] = "write"
 *     argv[1] = "my file.txt"
 *     argv[2] = "Hello World"
 *
 * argv[] points into buffer[].
 *
 * Therefore:
 *
 *     - no memory allocation is required
 *     - ParsedCommand owns its argument storage
 *     - the structure must remain alive while argv[] is used
 */
typedef struct
{
    int argc;

    char *argv[MAX_CMD_ARGS];

    char buffer[MAX_CMD_LEN];

} ParsedCommand;


/*
 * Parse a raw shell input line.
 *
 * The input line is copied into out->buffer and parsed in-place.
 * The caller's original string is not modified.
 *
 * Supported syntax:
 *
 *     command arg1 arg2
 *
 *     command "argument with spaces"
 *
 *     command 'argument with spaces'
 *
 *     command hello\ world
 *
 *     command "hello \"world\""
 *
 * Returns one of ParserResult.
 */
ParserResult parser_parse(const char *line,
                          ParsedCommand *out);


/*
 * Reset a ParsedCommand to an empty state.
 */
void parser_reset(ParsedCommand *cmd);


/*
 * Return a human-readable description of a parser result.
 *
 * The returned string is static and must not be freed.
 */
const char *parser_result_string(ParserResult result);


/*
 * Print a ParsedCommand.
 *
 * Primarily useful while developing/debugging the shell.
 */
void parser_debug(const ParsedCommand *cmd);

#endif /* SPIKE_PARSER_H */