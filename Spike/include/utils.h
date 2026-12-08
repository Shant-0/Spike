/*
 * ============================================================
 * File    : utils.h
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Common utility functions used throughout the simulator.
 *
 * This module contains small, dependency-free helper
 * functions for string handling and input validation.
 * ============================================================
 */

#ifndef MYOS_UTILS_H
#define MYOS_UTILS_H

#include <stddef.h>


/* ============================================================
 * String Utilities
 * ============================================================ */

/*
 * Remove trailing newline characters from a string.
 *
 * Removes:
 *     '\n'
 *     '\r'
 *
 * Example:
 *
 *     "hello\n" -> "hello"
 */
void trim_newline(
    char *text
);


/*
 * Remove leading and trailing whitespace.
 *
 * The operation is performed in-place.
 *
 * Returns the same pointer passed to the function.
 */
char *trim_whitespace(
    char *text
);


/*
 * Convert a string to lowercase.
 *
 * Operation is performed in-place.
 */
void to_lowercase(
    char *text
);


/*
 * Convert a string to uppercase.
 *
 * Operation is performed in-place.
 */
void to_uppercase(
    char *text
);


/*
 * Case-sensitive string comparison.
 *
 * Returns:
 *
 *     1 = equal
 *     0 = not equal
 */
int string_equals(
    const char *a,
    const char *b
);


/*
 * Case-insensitive string comparison.
 *
 * Returns:
 *
 *     1 = equal
 *     0 = not equal
 */
int string_equals_ignore_case(
    const char *a,
    const char *b
);

int str_ieq(const char *a, const char *b);


/*
 * Check whether a string is empty or contains only whitespace.
 *
 * Returns:
 *
 *     1 = empty
 *     0 = not empty
 */
int string_is_empty(
    const char *text
);


/*
 * Safely copy a string into a fixed-size destination.
 *
 * The destination is always null-terminated when
 * destination_size > 0.
 *
 * Returns:
 *
 *     1 = success
 *     0 = invalid argument
 */
int string_copy(
    char *destination,
    size_t destination_size,
    const char *source
);


/*
 * Safely append a string to a destination buffer.
 *
 * Returns:
 *
 *     1 = success
 *     0 = insufficient space / invalid argument
 */
int string_append(
    char *destination,
    size_t destination_size,
    const char *source
);


/* ============================================================
 * Character Utilities
 * ============================================================ */

/*
 * Check whether a character is whitespace.
 *
 * Returns:
 *
 *     1 = whitespace
 *     0 = otherwise
 */
int is_whitespace_char(
    char character
);


/*
 * Check whether a character is a digit.
 *
 * Returns:
 *
 *     1 = digit
 *     0 = otherwise
 */
int is_digit_char(
    char character
);


/* ============================================================
 * Number Utilities
 * ============================================================ */

/*
 * Safely parse an integer from a string.
 *
 * Returns:
 *
 *     1 = valid integer
 *     0 = invalid input
 *
 * The parsed value is stored in value.
 */
int parse_int(
    const char *text,
    int *value
);


/*
 * Clamp an integer to a specified range.
 */
int clamp_int(
    int value,
    int minimum,
    int maximum
);


/* ============================================================
 * Input Utilities
 * ============================================================ */

/*
 * Flush remaining characters from stdin until newline/EOF.
 */
void clear_input_buffer(void);

#endif /* MYOS_UTILS_H */