#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include "parser.h"

void trim_whitespace(char *str) {
    if (!str) return;
    char *start = str;
    char *end;
    while (isspace((unsigned char)*start)) start++;
    if (start != str) {
        memmove(str, start, strlen(start) + 1);
    }
    if (*str == 0) return;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
}

void to_lowercase(char *str) {
    for (; *str; ++str) *str = tolower((unsigned char)*str);
}

char* str_dup(const char* s) {
    if (!s) return NULL;
    char *res = strdup(s);
    // printf("[DEBUG] str_dup(%p): %s\n", (void*)res, res);
    return res;
}

void str_free_safe(char** ps) {
    if (ps && *ps) {
        // printf("[DEBUG] str_free(%p): %s\n", (void*)*ps, *ps);
        free(*ps);
        *ps = NULL;
    }
}
