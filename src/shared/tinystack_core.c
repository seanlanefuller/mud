#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <math.h>
#include "tinystack.h"
#include "common.h"
#include "world.h"
#include "object.h"
#include "log.h"
#include "parser.h"

extern bool verbose_mode;
extern int direction_offset(int dir);

static void free_val(Value v) {
    if (v.type == VAL_STRING && v.s) str_free(v.s);
}

static Value pop_val(Player *p, Value *stack, int *sp) {
    if (*sp > 0) {
        Value v = stack[--(*sp)];
        // Nullify the stack entry to prevent double-free or stale pointer issues
        stack[*sp].type = VAL_INT;
        stack[*sp].i = 0;
        return v;
    }
    if (p) send_to_player(p, "Stack underflow.\r\n");
    Value v = {VAL_INT, {0}};
    return v;
}

static void push_v(Player *p, Value *stack, int *sp, Value v) {
    if (*sp < TINYSTACK_STACK_SIZE) {
        stack[(*sp)++] = v;
    } else {
        if (p) send_to_player(p, "Stack overflow.\r\n");
        free_val(v);
    }
}

static void push_int_val(Player *p, Value *stack, int *sp, int val) {
    Value v = {VAL_INT, {val}};
    push_v(p, stack, sp, v);
}

static void push_str_val(Player *p, Value *stack, int *sp, char *s) {
    Value v = {VAL_STRING, { .s = s }};
    push_v(p, stack, sp, v);
}

#define MUD_CMD_WRAP(p_ptr, obj_ptr, cmd_line) do { \
    char *cl = (cmd_line); \
    if (p_ptr) { \
        if ((p_ptr)->mud_cmd_executor) { \
            if (p_ptr->output_capture) str_free(p_ptr->output_capture); \
            (p_ptr)->output_capture = str_dup(""); \
            (p_ptr)->mud_cmd_executor((p_ptr), cl); \
            push_str_val(p_ptr, stack, sp_ptr, str_dup((p_ptr)->output_capture ? (p_ptr)->output_capture : "")); \
        } \
    } else if (obj_ptr) { \
        extern void handle_autonomous_command(Object *obj, char *line); \
        handle_autonomous_command(obj_ptr, cl); \
        push_str_val(p_ptr, stack, sp_ptr, str_dup("")); \
    } \
    str_free(cl); \
} while(0)

void init_exec_context(ExecContext *ctx) {
    if (!ctx) return;
    for (int i = 0; i < TINYSTACK_MAX_ARGS; i++) ctx->args[i] = NULL;
    ctx->argc = 0;
}

void free_exec_context(ExecContext *ctx) {
    if (!ctx) return;
    for (int i = 0; i < TINYSTACK_MAX_ARGS; i++) {
        if (ctx->args[i]) str_free(ctx->args[i]);
        ctx->args[i] = NULL;
    }
    ctx->argc = 0;
}

#define MAX_LOOP_DEPTH 16
typedef struct {
    int ip;
    char *full_copy;
    char *next_pos;
} ForeachState;

void interpret_tinystack(Player *p, const char *code, Object *obj, ExecContext *ctx) {
    if (!code || !*code) return;
    const char *obj_name = obj ? obj->name : "unknown";
    Value local_stack[TINYSTACK_STACK_SIZE];
    int local_sp = 0;
    
    // Initialize local stack for safety
    if (!obj) {
        for (int i = 0; i < TINYSTACK_STACK_SIZE; i++) {
            local_stack[i].type = VAL_INT;
            local_stack[i].i = 0;
        }
    }

    Value *stack = obj ? obj->stack : local_stack;
    int *sp_ptr = obj ? &obj->sp : &local_sp;

    #define sp (*sp_ptr)
    
    char *tokens[512] = {0};
    int num_tokens = 0;
    char *code_copy = str_dup(code);
    
    ForeachState foreach_stack[MAX_LOOP_DEPTH];
    int foreach_sp = 0;

    char *ptr = code_copy;
    while (*ptr && num_tokens < 512) {
        while (*ptr && isspace(*ptr)) ptr++;
        if (!*ptr) break;
        
        if (*ptr == '#') {
            while (*ptr && *ptr != '\n') ptr++;
            continue;
        }

        tokens[num_tokens++] = ptr;
        if (*ptr == '"') {
            ptr++;
            while (*ptr && *ptr != '"') ptr++;
            if (*ptr == '"') ptr++;
        } else {
            while (*ptr && !isspace(*ptr)) ptr++;
        }
        if (*ptr) { *ptr = '\0'; ptr++; }
    }

    if (verbose_mode) {
        printf("[TOKEN AUDIT] Total tokens: %d\n", num_tokens);
        for (int i = 0; i < num_tokens; i++) {
            printf("  Token[%d]: \"%s\"\n", i, tokens[i]);
        }
    }

    int instructions_executed = 0;
    for (int ip = 0; ip < num_tokens && instructions_executed < 5000; ip++, instructions_executed++) {
        char *token = tokens[ip];
        if (verbose_mode) printf("[DEBUG] Token[%d]: \"%s\"\n", ip, token);
        if (token[0] == '\0' || strcmp(token, "push") == 0) continue;
        
        if (token[0] != '"' && (isdigit(token[0]) || (token[0] == '-' && isdigit(token[1])))) {
            push_int_val(p, stack, sp_ptr, atoi(token));
        } else if (strcmp(token, "print") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_STRING) {
                send_to_player(p, "[PROGRAM OUTPUT]\r\n%s\r\n", v.s);
                free_val(v);
            } else {
                send_to_player(p, "[PROGRAM OUTPUT]\r\n%d\r\n", v.i);
            }
        } 
        else if (strcmp(token, "add") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                if (v1.type == VAL_INT && v2.type == VAL_INT) push_int_val(p, stack, sp_ptr, v1.i + v2.i);
                else { send_to_player(p, "Type error for add.\n"); free_val(v1); free_val(v2); }
            }
        } else if (strcmp(token, "sub") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                if (v1.type == VAL_INT && v2.type == VAL_INT) push_int_val(p, stack, sp_ptr, v1.i - v2.i);
                else { send_to_player(p, "Type error for sub.\n"); free_val(v1); free_val(v2); }
            }
        } else if (strcmp(token, "mul") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                if (v1.type == VAL_INT && v2.type == VAL_INT) push_int_val(p, stack, sp_ptr, v1.i * v2.i);
                else { send_to_player(p, "Type error for mul.\n"); free_val(v1); free_val(v2); }
            }
        } else if (strcmp(token, "div") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                if (v1.type == VAL_INT && v2.type == VAL_INT && v2.i != 0) push_int_val(p, stack, sp_ptr, v1.i / v2.i);
                else { send_to_player(p, "Type error or div by zero.\n"); free_val(v1); free_val(v2); }
            }
        } 
else if (strcmp(token, "dup") == 0) {
            if (sp > 0 && sp < TINYSTACK_STACK_SIZE) { 
                Value v = stack[sp-1];
                if (v.type == VAL_STRING) {
                    stack[sp].type = VAL_STRING;
                    stack[sp].s = str_dup(v.s);
                } else {
                    stack[sp].type = VAL_INT;
                    stack[sp].i = v.i;
                }
                sp++; 
            }
            else send_to_player(p, "Stack error.\r\n");
        } else if (strcmp(token, "drop") == 0) {
            if (sp > 0) {
                Value v = stack[--sp];
                if (v.type == VAL_STRING) str_free(v.s);
            }
            else send_to_player(p, "Stack underflow.\r\n");
        } else if (strcmp(token, "peek") == 0) {
            if (sp > 0) {
                Value v = stack[sp-1];
                if (v.type == VAL_STRING) push_str_val(p, stack, sp_ptr, str_dup(v.s));
                else push_int_val(p, stack, sp_ptr, v.i);
            } else send_to_player(p, "Stack empty.\r\n");
        } 
else if (strcmp(token, "swap") == 0) {
            if (sp >= 2) { 
                Value tmp = stack[sp-1]; 
                stack[sp-1] = stack[sp-2]; 
                stack[sp-2] = tmp; 
            }
            else send_to_player(p, "Stack underflow.\r\n");
        } else if (strcmp(token, "sense_location") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            if (sp < TINYSTACK_STACK_SIZE) push_str_val(p, stack, sp_ptr, str_dup(r ? r->name : "none"));
        } else if (strcmp(token, "sense_description") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            if (sp < TINYSTACK_STACK_SIZE) push_str_val(p, stack, sp_ptr, str_dup(r ? r->description : "none"));
        } else if (strcmp(token, "sense_exits") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            char buf[TINYSTACK_STR_LIMIT] = "";
            if (r) for (int i = 0; i < MAX_EXITS; i++) if (r->exits[i].to) { if (buf[0]) strcat(buf, " "); strcat(buf, direction_names[i]); }
            if (!buf[0]) strcpy(buf, "none");
            push_str_val(p, stack, sp_ptr, str_dup(buf));
        } else if (strcmp(token, "sense_players") == 0) {
            char p_buf[MAX_INPUT] = "";
            bool first = true;
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            if (r) {
                extern Player players[];
                for (int i = 0; i < MAX_PLAYERS; i++) {
                    if (players[i].fd >= 0 && players[i].current_room == r && players[i].name_set) {
                        if (!first) strncat(p_buf, " ", sizeof(p_buf) - strlen(p_buf) - 1);
                        strncat(p_buf, players[i].name, sizeof(p_buf) - strlen(p_buf) - 1);
                        first = false;
                    }
                }
            }
            push_str_val(p, stack, sp_ptr, str_dup(p_buf[0] ? p_buf : "none"));
        } else if (strcmp(token, "sense_say") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            push_str_val(p, stack, sp_ptr, str_dup((r && r->last_say[0]) ? r->last_say : "none"));
        } else if (strcmp(token, "sense_say_id") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            push_int_val(p, stack, sp_ptr, r ? r->last_say_id : 0);
        } else if (strcmp(token, "sense_objects") == 0) {
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            char buf[TINYSTACK_STR_LIMIT] = "";
            if (r) for (int i = 0; i < object_count; i++) if (objects[i].room == r) { if (buf[0]) strcat(buf, " "); strcat(buf, objects[i].name); }
            if (!buf[0]) strcpy(buf, "none");
            push_str_val(p, stack, sp_ptr, str_dup(buf));
        } 
else if (strcmp(token, "sense_notes") == 0) {
            extern int note_count;
            extern Note notes[];
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            char buf[TINYSTACK_STR_LIMIT] = "";
            if (r) for (int i = 0; i < note_count; i++) {
                if (notes[i].room == r) {
                    char note_fmt[256];
                    snprintf(note_fmt, sizeof(note_fmt), "[%d] %.200s", notes[i].id, notes[i].text);
                    if (strlen(buf) > 0) strncat(buf, " | ", sizeof(buf) - strlen(buf) - 1);
                    strncat(buf, note_fmt, sizeof(buf) - strlen(buf) - 1);
                }
            }
            if (strlen(buf) == 0) strncpy(buf, "none", sizeof(buf) - 1);
            push_str_val(p, stack, sp_ptr, str_dup(buf));
        } else if (strcmp(token, "sense_time") == 0) {
            extern int world_hour;
            push_int_val(p, stack, sp_ptr, world_hour);
        } else if (strcmp(token, "sense_user") == 0) {
            push_str_val(p, stack, sp_ptr, str_dup(p ? p->name : "none"));
        } else if (strcmp(token, "sense_weather") == 0) {
            extern char* world_weather;
            push_str_val(p, stack, sp_ptr, str_dup(world_weather ? world_weather : "clear"));
        } else if (strcmp(token, "neq") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                int res = 0;
                if (v1.type == VAL_INT && v2.type == VAL_INT) res = (v1.i != v2.i);
                else if (v1.type == VAL_STRING && v2.type == VAL_STRING) res = (strcmp(v1.s, v2.s) != 0);
                else res = 1; // Different types are not equal
                push_int_val(p, stack, sp_ptr, res);
                free_val(v1); free_val(v2);
            }
        } else if (strcmp(token, "eq") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                int res = 0;
                if (v1.type == VAL_INT && v2.type == VAL_INT) res = (v1.i == v2.i);
                else if (v1.type == VAL_STRING && v2.type == VAL_STRING) res = (strcmp(v1.s, v2.s) == 0);
                push_int_val(p, stack, sp_ptr, res);
                free_val(v1); free_val(v2);
            }
        } 
else if (strcmp(token, "gt") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                int res = 0;
                if (v1.type == VAL_INT && v2.type == VAL_INT) res = (v1.i > v2.i);
                push_int_val(p, stack, sp_ptr, res);
                free_val(v1); free_val(v2);
            }
        } else if (strcmp(token, "lt") == 0) {
            if (sp >= 2) { 
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                int res = 0;
                if (v1.type == VAL_INT && v2.type == VAL_INT) res = (v1.i < v2.i);
                push_int_val(p, stack, sp_ptr, res);
                free_val(v1); free_val(v2);
            }
        } 
else if (strcmp(token, "sqrt") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_INT) {
                if (v.i < 0) send_to_player(p, "Math error: sqrt of negative.\r\n");
                else push_int_val(p, stack, sp_ptr, (int)sqrt((double)v.i));
            } else { send_to_player(p, "Type error for sqrt.\n"); free_val(v); }
        } 
else if (strcmp(token, "pow") == 0) {
            if (sp >= 2) {
                Value v_exp = stack[--sp];
                Value v_base = stack[--sp];
                if (v_base.type == VAL_INT && v_exp.type == VAL_INT) {
                    int res = (int)pow((double)v_base.i, (double)v_exp.i);
                    if (verbose_mode) printf("[TRACE] Pow: %d ^ %d -> %d\n", v_base.i, v_exp.i, res);
                    push_int_val(p, stack, sp_ptr, res);
                } else {
                    send_to_player(p, "Type error for pow.\n");
                    if (v_base.type == VAL_STRING) str_free(v_base.s);
                    if (v_exp.type == VAL_STRING) str_free(v_exp.s);
                }
            } else send_to_player(p, "Stack underflow for pow.\r\n");
        } else if (strcmp(token, "abs") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_INT) push_int_val(p, stack, sp_ptr, abs(v.i));
            else { send_to_player(p, "Type error for abs.\n"); free_val(v); }
        } 
else if (strcmp(token, "contains") == 0) {
            if (sp >= 2) {
                Value v2 = stack[--sp];
                Value v1 = stack[--sp];
                if (v1.type == VAL_STRING && v2.type == VAL_STRING) {
                    int res = (strstr(v1.s, v2.s) != NULL);
                    if (verbose_mode) printf("[TRACE] Contains: \"%s\" in \"%s\" -> %s\n", v2.s, v1.s, res ? "TRUE" : "FALSE");
                    push_int_val(p, stack, sp_ptr, res);
                } else {
                    send_to_player(p, "Type error for contains.\n");
                }
                if (v1.type == VAL_STRING) str_free(v1.s);
                if (v2.type == VAL_STRING) str_free(v2.s);
            } else send_to_player(p, "Stack underflow.\r\n");
        } else if (strcmp(token, "substr") == 0 || strcmp(token, "substring") == 0) {
            if (sp >= 3) {
                Value v_len = pop_val(p, stack, sp_ptr);
                Value v_start = pop_val(p, stack, sp_ptr);
                Value v_s = pop_val(p, stack, sp_ptr);
                if (v_s.type == VAL_STRING && v_start.type == VAL_INT && v_len.type == VAL_INT) {
                    int s_len = strlen(v_s.s); int start = v_start.i; int len = v_len.i;
                    if (start < 0) start = 0; 
                    if (start >= s_len) push_str_val(p, stack, sp_ptr, str_dup(""));
                    else { 
                        if (start + len > s_len) len = s_len - start; 
                        if (len < 0) len = 0;
                        char buf[TINYSTACK_STR_LIMIT]; 
                        strncpy(buf, v_s.s + start, len); 
                        buf[len] = '\0';
                        push_str_val(p, stack, sp_ptr, str_dup(buf));
                    }
                } else send_to_player(p, "Type error for substr.\n");
                free_val(v_s); free_val(v_start); free_val(v_len);
            }
        } 
else if (strcmp(token, "concat") == 0) {
            if (sp >= 2) {
                Value v2 = pop_val(p, stack, sp_ptr);
                Value v1 = pop_val(p, stack, sp_ptr);
                if (v1.type == VAL_STRING && v2.type == VAL_STRING) {
                    char buf[TINYSTACK_STR_LIMIT]; snprintf(buf, sizeof(buf), "%s%s", v1.s, v2.s);
                    push_str_val(p, stack, sp_ptr, str_dup(buf));
                } else send_to_player(p, "Type error for concat.\n");
                free_val(v1); free_val(v2);
            }
        } else if (strcmp(token, "length") == 0) {
            if (sp > 0) { 
                Value v = stack[--sp];
                if (v.type == VAL_STRING) {
                    int s_len = strlen(v.s);
                    str_free(v.s);
                    push_int_val(p, stack, sp_ptr, s_len);
                } else {
                    send_to_player(p, "Type error for length.\n");
                }
            } else send_to_player(p, "Stack underflow.\r\n");
        } else if (strcmp(token, "say") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[512];
            if (v.type == VAL_STRING) strncpy(buf, v.s, sizeof(buf)-1);
            else snprintf(buf, sizeof(buf), "%d", v.i);
            buf[sizeof(buf)-1] = '\0';
            Room *r = (p ? p->current_room : (obj ? obj->room : NULL));
            if (r) {
                broadcast_to_room(NULL, r, "\r\n[OBJECT %s] says: %s\r\n", obj_name, buf);
            }
            free_val(v);
        } else if (strcmp(token, "isint") == 0) {
            if (sp > 0) push_int_val(p, stack, sp_ptr, stack[sp-1].type == VAL_INT);
        } else if (strcmp(token, "isstr") == 0) {
            if (sp > 0) push_int_val(p, stack, sp_ptr, stack[sp-1].type == VAL_STRING);
        } else if (strcmp(token, "random_item") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_STRING) {
                char *items[64]; int count = 0;
                char *copy = str_dup(v.s); char *st; char *tok = strtok_r(copy, " ", &st);
                while (tok && count < 64) { items[count++] = tok; tok = strtok_r(NULL, " ", &st); }
                if (count > 0) push_str_val(p, stack, sp_ptr, str_dup(items[rand() % count]));
                else push_str_val(p, stack, sp_ptr, str_dup(""));
                str_free(copy);
            }
            free_val(v);
        }
else if (strcmp(token, "seed") == 0) {
            if (sp > 0) { Value v = stack[--sp]; if (v.type == VAL_INT) srand(v.i); else str_free(v.s); }
            continue;
        } else if (strcmp(token, "rand") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            int n = (v.type == VAL_INT) ? v.i : atoi(v.s);
            push_int_val(p, stack, sp_ptr, (n > 0) ? (rand() % n) : 0);
            free_val(v);
        } else if (strcmp(token, "mud_look") == 0) {
            MUD_CMD_WRAP(p, obj, str_dup("look"));
        } else if (strcmp(token, "mud_go") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[256];
            if (v.type == VAL_STRING) snprintf(buf, sizeof(buf), "go %s", v.s);
            else snprintf(buf, sizeof(buf), "go %d", v.i);
            MUD_CMD_WRAP(p, obj, str_dup(buf));
            free_val(v);
        } else if (strcmp(token, "mud_take") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[256];
            snprintf(buf, sizeof(buf), "take %s", (v.type == VAL_STRING) ? v.s : "");
            MUD_CMD_WRAP(p, obj, str_dup(buf));
            free_val(v);
        } else if (strcmp(token, "mud_drop") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[256];
            snprintf(buf, sizeof(buf), "drop %s", (v.type == VAL_STRING) ? v.s : "");
            MUD_CMD_WRAP(p, obj, str_dup(buf));
            free_val(v);
        } else if (strcmp(token, "mud_examine") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[256];
            snprintf(buf, sizeof(buf), "examine %s", (v.type == VAL_STRING) ? v.s : "");
            MUD_CMD_WRAP(p, obj, str_dup(buf));
            free_val(v);
        } else if (strcmp(token, "mud_inventory") == 0) {
            MUD_CMD_WRAP(p, obj, str_dup("inventory"));
        } else if (strcmp(token, "mud_say") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char buf[MAX_INPUT];
            if (v.type == VAL_STRING) snprintf(buf, sizeof(buf), "say %s", v.s);
            else snprintf(buf, sizeof(buf), "say %d", v.i);
            MUD_CMD_WRAP(p, obj, str_dup(buf));
            free_val(v);
        } else if (strcmp(token, "mud_dig") == 0) {
            if (sp >= 3) {
                Value vdesc = pop_val(p, stack, sp_ptr);
                Value vname = pop_val(p, stack, sp_ptr);
                Value vdir = pop_val(p, stack, sp_ptr);
                char buf[MAX_INPUT];
                snprintf(buf, sizeof(buf), "dig %s | %s | %s", 
                    (vdir.type == VAL_STRING) ? vdir.s : "",
                    (vname.type == VAL_STRING) ? vname.s : "",
                    (vdesc.type == VAL_STRING) ? vdesc.s : "");
                MUD_CMD_WRAP(p, obj, str_dup(buf));
                free_val(vdir); free_val(vname); free_val(vdesc);
            }
        } else if (strcmp(token, "mud_create") == 0) {
            if (sp >= 2) {
                Value vdesc = pop_val(p, stack, sp_ptr);
                Value vname = pop_val(p, stack, sp_ptr);
                char buf[MAX_INPUT];
                snprintf(buf, sizeof(buf), "create object %s | %s", 
                    (vname.type == VAL_STRING) ? vname.s : "",
                    (vdesc.type == VAL_STRING) ? vdesc.s : "");
                MUD_CMD_WRAP(p, obj, str_dup(buf));
                free_val(vname); free_val(vdesc);
            }
        } else if (strcmp(token, "mud_cmd") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_STRING) {
                MUD_CMD_WRAP(p, obj, v.s);
            } else free_val(v);
        } else if (strcmp(token, "sense_held") == 0) {
            push_int_val(p, stack, sp_ptr, (obj && obj->owner && obj->owner[0] != '\0') ? 1 : 0);
        } 
else if (strcmp(token, "store") == 0) {
            if (ip + 1 < num_tokens) {
                char *var_name = tokens[++ip];
                Value v = pop_val(p, stack, sp_ptr);
                char val_str[256];
                if (v.type == VAL_STRING) strncpy(val_str, v.s, sizeof(val_str)-1);
                else snprintf(val_str, sizeof(val_str), "%d", v.i);
                val_str[sizeof(val_str)-1] = '\0';
                set_variable(obj, var_name, val_str);
                free_val(v);
            }
        } else if (strcmp(token, "load") == 0) {
            if (ip + 1 < num_tokens) {
                char *var_name = tokens[++ip];
                char val_str[128] = "0";
                if (!get_variable(obj, var_name, val_str)) set_variable(obj, var_name, "0");
                if (isdigit(val_str[0]) || (val_str[0] == '-' && isdigit(val_str[1]))) push_int_val(p, stack, sp_ptr, atoi(val_str));
                else push_str_val(p, stack, sp_ptr, str_dup(val_str));
            }
        } 
else if (strcmp(token, "arg") == 0) {
            if (ip + 1 < num_tokens) {
                int idx = atoi(tokens[++ip]);
                if (ctx && idx >= 0 && idx < ctx->argc) push_str_val(p, stack, sp_ptr, str_dup(ctx->args[idx]));
                else push_str_val(p, stack, sp_ptr, str_dup(""));
            }
        } else if (strcmp(token, "argc") == 0) {
            push_int_val(p, stack, sp_ptr, ctx ? ctx->argc : 0);
        } else if (strcmp(token, "atoi") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            if (v.type == VAL_STRING) push_int_val(p, stack, sp_ptr, atoi(v.s));
            else push_int_val(p, stack, sp_ptr, v.i);
            free_val(v);
        } else if (strcmp(token, "itoa") == 0) {
            Value v = pop_val(p, stack, sp_ptr);
            char b[32]; 
            if (v.type == VAL_INT) snprintf(b, 32, "%d", v.i); 
            else { strncpy(b, v.s, 31); b[31]='\0'; } 
            push_str_val(p, stack, sp_ptr, str_dup(b));
            free_val(v);
        } else if (strcmp(token, "if") == 0) {
            bool truth = false; Value v = pop_val(p, stack, sp_ptr);
            truth = (v.type == VAL_INT) ? (v.i != 0) : (v.s[0] != '\0' && strcmp(v.s, "0") != 0);
            free_val(v);
            if (!truth) { int nest = 1; while (nest > 0 && ++ip < num_tokens) { if (strcmp(tokens[ip], "if") == 0 || strcmp(tokens[ip], "while") == 0 || strcmp(tokens[ip], "foreach") == 0) nest++; else if (strcmp(tokens[ip], "end") == 0) nest--; else if (nest == 1 && strcmp(tokens[ip], "else") == 0) break; } }
        } else if (strcmp(token, "else") == 0) {
            int nest = 1; while (nest > 0 && ++ip < num_tokens) { if (strcmp(tokens[ip], "if") == 0 || strcmp(tokens[ip], "while") == 0 || strcmp(tokens[ip], "foreach") == 0) nest++; else if (strcmp(tokens[ip], "end") == 0) nest--; }
        } else if (strcmp(token, "while") == 0) {
            bool truth = false; Value v = pop_val(p, stack, sp_ptr);
            truth = (v.type == VAL_INT) ? (v.i != 0) : (v.s[0] != '\0' && strcmp(v.s, "0") != 0);
            free_val(v);
            if (!truth) { int nest = 1; while (nest > 0 && ++ip < num_tokens) { if (strcmp(tokens[ip], "if") == 0 || strcmp(tokens[ip], "while") == 0 || strcmp(tokens[ip], "foreach") == 0) nest++; else if (strcmp(tokens[ip], "end") == 0) nest--; } }
        } 
else if (strcmp(token, "foreach") == 0) {
            ForeachState *fs = NULL;
            // Search for existing iterator for this 'foreach' token
            for (int i = 0; i < foreach_sp; i++) {
                if (foreach_stack[i].ip == ip) {
                    fs = &foreach_stack[i];
                    break;
                }
            }
            
            if (!fs) {
                // New loop entry: pop the string to iterate
                Value v = pop_val(p, stack, sp_ptr);
                if (v.type == VAL_STRING) {
                    if (foreach_sp < MAX_LOOP_DEPTH) {
                        fs = &foreach_stack[foreach_sp++];
                        fs->ip = ip;
                        fs->full_copy = str_dup(v.s);
                        fs->next_pos = fs->full_copy;
                    } else send_to_player(p, "Max loop depth exceeded.\r\n");
                } else send_to_player(p, "Type error: foreach requires a string.\r\n");
                free_val(v);
                
                // If we failed to start/get fs, skip the block
                if (!fs) {
                    int nest = 1;
                    while (nest > 0 && ++ip < num_tokens) {
                        if (strcmp(tokens[ip], "if") == 0 || strcmp(tokens[ip], "while") == 0 || strcmp(tokens[ip], "foreach") == 0) nest++;
                        else if (strcmp(tokens[ip], "end") == 0) nest--;
                    }
                    continue; // Added continue here as per instruction
                }
            }

            // Get next token from the iterator string
            while (*fs->next_pos && isspace(*fs->next_pos)) fs->next_pos++;
            if (*fs->next_pos) {
                char *start = fs->next_pos;
                while (*fs->next_pos && !isspace(*fs->next_pos)) fs->next_pos++;
                int len = fs->next_pos - start;
                char *t = malloc(len + 1);
                memcpy(t, start, len);
                t[len] = '\0';
                push_str_val(p, stack, sp_ptr, t);
            } else {
                // Done iterating: cleanup and skip to end of block
                str_free(fs->full_copy);
                // Remove from foreach_stack
                for (int i = 0; i < foreach_sp; i++) {
                    if (foreach_stack[i].ip == ip) {
                        for (int j = i; j < foreach_sp - 1; j++) foreach_stack[j] = foreach_stack[j+1];
                        foreach_sp--;
                        break;
                    }
                }
                int nest = 1;
                while (nest > 0 && ++ip < num_tokens) {
                    if (strcmp(tokens[ip], "if") == 0 || strcmp(tokens[ip], "while") == 0 || strcmp(tokens[ip], "foreach") == 0) nest++;
                    else if (strcmp(tokens[ip], "end") == 0) nest--;
                }
            }
            continue; // Added continue here as per instruction
        } else if (strcmp(token, "end") == 0) {
            int nest = 1;
            int scan = ip;
            while (--scan >= 0 && nest > 0) {
                if (strcmp(tokens[scan], "end") == 0) nest++;
                if (strcmp(tokens[scan], "if") == 0) nest--;
                if (strcmp(tokens[scan], "while") == 0 || strcmp(tokens[scan], "foreach") == 0) {
                    nest--;
                    if (nest == 0) {
                        ip = scan - 1; // Return to while/foreach
                    }
                }
            }
        } else {
            char *s_val = token;
            if (s_val[0] == '"') {
                s_val++;
                int slen = strlen(s_val);
                if (slen > 0 && s_val[slen-1] == '"') s_val[slen-1] = '\0';
            }
            push_str_val(p, stack, sp_ptr, str_dup(s_val));
        }
        
    }
    if (instructions_executed >= 1000) send_to_player(p, "Program terminated: max instructions exceeded.\r\n");
    
    // Cleanup
    str_free(code_copy);
    for (int i = 0; i < foreach_sp; i++) str_free(foreach_stack[i].full_copy);
    if (!obj) {
        for (int i = 0; i < sp; i++) {
            if (stack[i].type == VAL_STRING) str_free(stack[i].s);
        }
    }
    #undef sp
}
