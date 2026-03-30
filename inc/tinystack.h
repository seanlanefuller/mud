#ifndef TINYSTACK_H
#define TINYSTACK_H

#include <stdbool.h>

struct Player_struct;
typedef struct Player_struct Player;
struct Object_struct;
typedef struct Object_struct Object;

#define TINYSTACK_MAX_ARGS 8

#define TINYSTACK_STACK_SIZE 32
#define TINYSTACK_STR_LIMIT 1024

typedef enum {
    VAL_INT,
    VAL_STRING
} ValueType;

typedef struct {
    ValueType type;
    union {
        int i;
        char *s;
    };
} Value;

typedef struct {
    char *args[TINYSTACK_MAX_ARGS]; // dynamically allocated
    int argc;
} ExecContext;

void init_exec_context(ExecContext *ctx);
void free_exec_context(ExecContext *ctx);

void interpret_tinystack(Player *p, const char *code, Object *obj, ExecContext *ctx);

#endif
