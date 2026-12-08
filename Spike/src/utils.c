/*
 * ============================================================
 * File    : utils.c
 * Project : myOS Simulator
 *
 * Description:
 * ------------------------------------------------------------
 * Implementation of common utility functions.
 * ============================================================
 */

#include "utils.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


/* ============================================================
 * String Utilities
 * ============================================================ */

void trim_newline(
    char *text)
{
    size_t length;

    if (text == NULL)
    {
        return;
    }

    length =
        strlen(text);

    while (length > 0)
    {
        if (text[length - 1] == '\n' ||
            text[length - 1] == '\r')
        {
            text[length - 1] = '\0';
            length--;
        }
        else
        {
            break;
        }
    }
}


/* ------------------------------------------------------------
 * Trim Whitespace
 * ------------------------------------------------------------ */

char *trim_whitespace(
    char *text)
{
    char *start;
    char *end;

    if (text == NULL)
    {
        return NULL;
    }

    /*
     * Find first non-whitespace character.
     */
    start = text;

    while (*start != '\0' &&
           isspace((unsigned char)*start))
    {
        start++;
    }

    /*
     * If the string is entirely whitespace,
     * make it empty.
     */
    if (*start == '\0')
    {
        text[0] = '\0';

        return text;
    }

    /*
     * Move the useful portion to the beginning.
     */
    if (start != text)
    {
        memmove(
            text,
            start,
            strlen(start) + 1
        );
    }

    /*
     * Find the end of the resulting string.
     */
    end =
        text + strlen(text);

    while (end > text &&
           isspace((unsigned char)end[-1]))
    {
        end--;
    }

    *end = '\0';

    return text;
}


/* ------------------------------------------------------------
 * Lowercase
 * ------------------------------------------------------------ */

void to_lowercase(
    char *text)
{
    if (text == NULL)
    {
        return;
    }

    while (*text != '\0')
    {
        *text =
            (char)tolower(
                (unsigned char)*text
            );

        text++;
    }
}


/* ------------------------------------------------------------
 * Uppercase
 * ------------------------------------------------------------ */

void to_uppercase(
    char *text)
{
    if (text == NULL)
    {
        return;
    }

    while (*text != '\0')
    {
        *text =
            (char)toupper(
                (unsigned char)*text
            );

        text++;
    }
}


/* ------------------------------------------------------------
 * String Equals
 * ------------------------------------------------------------ */

int string_equals(
    const char *a,
    const char *b)
{
    if (a == NULL ||
        b == NULL)
    {
        return 0;
    }

    return strcmp(a, b) == 0;
}


/* ------------------------------------------------------------
 * Case-Insensitive Equals
 * ------------------------------------------------------------ */

int string_equals_ignore_case(
    const char *a,
    const char *b)
{
    if (a == NULL ||
        b == NULL)
    {
        return 0;
    }

    while (*a != '\0' &&
           *b != '\0')
    {
        unsigned char ca =
            (unsigned char)*a;

        unsigned char cb =
            (unsigned char)*b;

        if (tolower(ca) !=
            tolower(cb))
        {
            return 0;
        }

        a++;
        b++;
    }

    return *a == '\0' &&
           *b == '\0';
}


int str_ieq(const char *a, const char *b)
{
    return string_equals_ignore_case(a, b);
}


/* ------------------------------------------------------------
 * String Empty Check
 * ------------------------------------------------------------ */

int string_is_empty(
    const char *text)
{
    if (text == NULL)
    {
        return 1;
    }

    while (*text != '\0')
    {
        if (!isspace(
                (unsigned char)*text))
        {
            return 0;
        }

        text++;
    }

    return 1;
}


/* ------------------------------------------------------------
 * Safe String Copy
 * ------------------------------------------------------------ */

int string_copy(
    char *destination,
    size_t destination_size,
    const char *source)
{
    size_t source_length;

    if (destination == NULL ||
        source == NULL ||
        destination_size == 0)
    {
        return 0;
    }

    source_length =
        strlen(source);

    /*
     * Not enough room, including '\0'.
     */
    if (source_length >= destination_size)
    {
        destination[0] = '\0';

        return 0;
    }

    memcpy(
        destination,
        source,
        source_length + 1
    );

    return 1;
}


/* ------------------------------------------------------------
 * Safe String Append
 * ------------------------------------------------------------ */

int string_append(
    char *destination,
    size_t destination_size,
    const char *source)
{
    size_t destination_length;
    size_t source_length;

    if (destination == NULL ||
        source == NULL ||
        destination_size == 0)
    {
        return 0;
    }

    destination_length =
        strlen(destination);

    source_length =
        strlen(source);

    /*
     * destination_length +
     * source_length +
     * null terminator
     */
    if (destination_length +
            source_length + 1 >
        destination_size)
    {
        return 0;
    }

    memcpy(
        destination + destination_length,
        source,
        source_length + 1
    );

    return 1;
}


/* ============================================================
 * Character Utilities
 * ============================================================ */

int is_whitespace_char(
    char character)
{
    return isspace(
        (unsigned char)character
    ) != 0;
}


int is_digit_char(
    char character)
{
    return isdigit(
        (unsigned char)character
    ) != 0;
}


/* ============================================================
 * Number Utilities
 * ============================================================ */

int parse_int(
    const char *text,
    int *value)
{
    char *end;
    long result;

    if (text == NULL ||
        value == NULL)
    {
        return 0;
    }

    /*
     * Skip leading whitespace.
     */
    while (isspace(
               (unsigned char)*text))
    {
        text++;
    }

    /*
     * Empty input.
     */
    if (*text == '\0')
    {
        return 0;
    }

    errno = 0;

    result =
        strtol(
            text,
            &end,
            10
        );

    /*
     * Conversion failed.
     */
    if (text == end)
    {
        return 0;
    }

    /*
     * Number is outside the range of int.
     */
    if (errno == ERANGE ||
        result < INT_MIN ||
        result > INT_MAX)
    {
        return 0;
    }

    /*
     * Only whitespace may follow the number.
     */
    while (isspace(
               (unsigned char)*end))
    {
        end++;
    }

    if (*end != '\0')
    {
        return 0;
    }

    *value =
        (int)result;

    return 1;
}


/* ------------------------------------------------------------
 * Clamp Integer
 * ------------------------------------------------------------ */

int clamp_int(
    int value,
    int minimum,
    int maximum)
{
    if (minimum > maximum)
    {
        /*
         * Invalid range.
         *
         * Returning minimum keeps the function deterministic
         * without requiring an error subsystem.
         */
        return minimum;
    }

    if (value < minimum)
    {
        return minimum;
    }

    if (value > maximum)
    {
        return maximum;
    }

    return value;
}


/* ============================================================
 * Input Utilities
 * ============================================================ */

void clear_input_buffer(void)
{
    int character;

    while ((character = getchar()) != '\n' &&
           character != EOF)
    {
        /*
         * Discard remaining input.
         */
    }
}