#ifndef OBJECT_H
#define OBJECT_H

#include <stdbool.h>
#include "world.h"

#include "tinystack.h"

#define MAX_OBJECTS 1024
#define MAX_VARS 32

typedef struct {
    char *name;         // dynamically allocated
    char *value;        // dynamically allocated
} Var;

typedef struct Object_struct {
    char *id;           // dynamically allocated
    char *name;         // dynamically allocated
    char *description;  // dynamically allocated
    Room *room;
    char *owner;        // dynamically allocated
    char *program;      // dynamically allocated
    Var vars[MAX_VARS];
    int var_count;

    // Persistent TinyStack Stack (Unified)
    Value stack[TINYSTACK_STACK_SIZE];
    int sp;
} Object;

extern Object objects[MAX_OBJECTS];
extern int object_count;

void init_var(Var *v);
void free_var(Var *v);
void init_object(Object *obj);
void free_object(Object *obj);
void init_objects();
Object* find_object_by_id(const char *id);
Object* find_object_by_name(const char *name);
void add_object(const char *id, const char *name, const char *desc, Room *room, const char *owner);
void set_variable(Object *obj, const char *name, const char *value);
bool get_variable(Object *obj, const char *name, char *out_value);

#endif
