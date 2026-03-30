#ifndef PARSER_H
#define PARSER_H

void trim_whitespace(char *str);
void to_lowercase(char *str);

// Helper for splitting | separated fields
int parser_split_fields(char *input, char **fields, int max_fields);

// Helper for safe string allocation and deallocation
char* str_dup(const char* s);
void str_free_safe(char** ps);
#define str_free(s) str_free_safe(&(s))

#endif
