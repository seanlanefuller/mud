#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include "tinystack.h"
#include "world.h"
#include "object.h"
#include "parser.h"
#include "common.h"

// Global flags
bool verbose_mode = false;
bool is_replaying = false;
bool mud_commands_enabled = false;

// Shared constants from world server
const char* direction_names[] = { "north", "south", "east", "west" };
const char* direction_opposites[] = { "south", "north", "west", "east" };

// Mock globals required by tinystack_core.c externs
int note_count = 0;
Note notes[MAX_NOTES];
Object objects[MAX_OBJECTS];
int object_count = 0;
int world_hour = 12;
char* world_weather = "sunny";
Player players[MAX_PLAYERS];

// Mock functions
void send_to_player(Player *p, const char *fmt, ...) {
    char buf[MAX_INPUT + 512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (p && p->output_capture) {
        size_t old_len = strlen(p->output_capture);
        size_t add_len = strlen(buf);
        char *new_buf = realloc(p->output_capture, old_len + add_len + 1);
        if (new_buf) {
            p->output_capture = new_buf;
            memcpy(p->output_capture + old_len, buf, add_len + 1);
        }
    }

    if (p && p->fd >= 0) {
        printf("%s", buf);
        fflush(stdout);
    }
}

void broadcast_to_room(Player *exclude, Room *room, const char *fmt, ...) {
    (void)exclude; (void)room;
    va_list args;
    va_start(args, fmt);
    vfprintf(stdout, fmt, args);
    va_end(args);
}

void log_event(const char *actor, const char *place, const char *action, const char *data) {
    if (verbose_mode) {
        printf("[LOG] %s @ %s | %s: %s\n", actor, place, action, data);
    }
}

void handle_autonomous_command(Object *obj, char *line) {
    (void)obj; (void)line;
}

// Minimal implementations of shared functions if not linking them
void set_variable(Object *obj, const char *name, const char *value) {
    for (int i = 0; i < obj->var_count; i++) {
        if (obj->vars[i].name && strcmp(obj->vars[i].name, name) == 0) {
            str_free(obj->vars[i].value);
            obj->vars[i].value = str_dup(value);
            return;
        }
    }
    if (obj->var_count < MAX_VARS) {
        obj->vars[obj->var_count].name = str_dup(name);
        obj->vars[obj->var_count].value = str_dup(value);
        obj->var_count++;
    }
}

bool get_variable(Object *obj, const char *name, char *out_value) {
    for (int i = 0; i < obj->var_count; i++) {
        if (obj->vars[i].name && strcmp(obj->vars[i].name, name) == 0) {
            strncpy(out_value, obj->vars[i].value, 127);
            out_value[127] = '\0';
            return true;
        }
    }
    return false;
}

int main(int argc, char *argv[]) {
    char *filename = NULL;
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "--held") == 0) {
            if (argv[i][1] == 'v' || (argv[i][1] == '-' && argv[i][2] == 'v')) verbose_mode = true;
        } else if (filename == NULL) {
            filename = argv[i];
        }
    }

    if (!filename) {
        fprintf(stderr, "Usage: %s [-v] <filename.stack>\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(filename, "r");
    if (!f) {
        perror("Error opening file");
        return 1;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char *code = malloc(size + 1);
    fread(code, 1, size, f);
    code[size] = '\0';
    fclose(f);

    // Setup mock environment
    Room mock_room;
    mock_room.id = str_dup("standalone");
    mock_room.name = str_dup("Standalone Environment");
    mock_room.description = str_dup("A virtual room for executing TinyStack programs.");
    memset(mock_room.exits, 0, sizeof(mock_room.exits));

    Object mock_obj;
    mock_obj.id = str_dup("obj0");
    mock_obj.name = str_dup("interpreter_obj");
    mock_obj.description = str_dup("Standalone interpreter object.");
    mock_obj.room = &mock_room;
    mock_obj.owner = str_dup("admin");
    mock_obj.program = str_dup(code);
    mock_obj.var_count = 0;
    for (int i = 0; i < MAX_VARS; i++) {
        mock_obj.vars[i].name = NULL;
        mock_obj.vars[i].value = NULL;
    }
    mock_obj.sp = 0;
    for (int i = 0; i < TINYSTACK_STACK_SIZE; i++) {
        mock_obj.stack[i].type = VAL_INT;
        mock_obj.stack[i].i = 0;
    }

    mock_obj.owner = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--held") == 0) {
            mock_obj.owner = str_dup("StandaloneUser");
            break;
        }
    }
    
    Player mock_player;
    mock_player.fd = 1; // STDOUT
    mock_player.name = str_dup("StandaloneUser");
    mock_player.current_room = &mock_room;

    ExecContext ctx;
    init_exec_context(&ctx);
    
    // Arguments for the script start after the filename
    bool found_file = false;
    for (int i = 1; i < argc; i++) {
        if (!found_file) {
            if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) continue;
            if (argv[i] == filename) { found_file = true; continue; }
        }
        if (found_file) {
            if (ctx.argc < TINYSTACK_MAX_ARGS) {
                ctx.args[ctx.argc++] = str_dup(argv[i]);
                // Also push to object's persistent stack as VAL_STRING
                if (mock_obj.sp < TINYSTACK_STACK_SIZE) {
                    mock_obj.stack[mock_obj.sp].type = VAL_STRING;
                    mock_obj.stack[mock_obj.sp].s = str_dup(argv[i]);
                    mock_obj.sp++;
                }
            }
        }
    }

    if (verbose_mode) {
        printf("--- Program Start: %s ---\n", filename);
    }

    interpret_tinystack(&mock_player, code, &mock_obj, &ctx);

    if (verbose_mode) {
        printf("\n--- Program End ---\n");
    }

    // Cleanup
    str_free(code);
    str_free(mock_room.id);
    str_free(mock_room.name);
    str_free(mock_room.description);
    str_free(mock_obj.id);
    str_free(mock_obj.name);
    str_free(mock_obj.description);
    str_free(mock_obj.owner);
    str_free(mock_obj.program);
    for (int i = 0; i < mock_obj.var_count; i++) {
        str_free(mock_obj.vars[i].name);
        str_free(mock_obj.vars[i].value);
    }
    for (int i = 0; i < mock_obj.sp; i++) {
        if (mock_obj.stack[i].type == VAL_STRING) str_free(mock_obj.stack[i].s);
    }
    str_free(mock_player.name);
    free_exec_context(&ctx);

    return 0;
}
