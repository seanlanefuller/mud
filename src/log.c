#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>
#include "log.h"
#include "world.h"
#include "object.h"
#include "parser.h"
#include "common.h"

bool is_replaying = false;

#define LOG_FILE "world.log"

// Externs for things still in main.c
extern int total_connections;
extern int next_note_id;
extern void add_note(int id, const char *text, const char *author, Room *room);
extern void remove_note(int id);
extern void update_known_player(const char *name, Room *room);

void log_event(const char *actor, const char *place, const char *action, const char *data) {
    if (is_replaying) return;
    FILE *f = fopen(LOG_FILE, "a");
    if (!f) return;
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char ts[20];
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S", tm_info);
    fprintf(f, "%s | %s | %s | %s | %s\n", ts, actor, place ? place : "none", action, data ? data : "");
    fflush(f);
    fclose(f);
}

void replay_log() {
    FILE *f = fopen(LOG_FILE, "r");
    if (!f) return;
    printf("Replaying %s...\n", LOG_FILE);
    is_replaying = true;
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        char *p = line;
        char *timestamp = p;
        p = strchr(p, '|'); if (p) { *p = '\0'; p++; } else continue;
        char *actor = p;
        p = strchr(p, '|'); if (p) { *p = '\0'; p++; } else continue;
        char *place = p;
        p = strchr(p, '|'); if (p) { *p = '\0'; p++; } else continue;
        char *action = p;
        p = strchr(p, '|'); if (p) { *p = '\0'; p++; } else { p = NULL; }
        char *data = p;
        (void)timestamp;
        
        trim_whitespace(actor);
        trim_whitespace(place);
        trim_whitespace(action);
        if (data) trim_whitespace(data);

        if (strncmp(actor, "player", 6) == 0) {
            int num = atoi(actor + 6);
            if (num > total_connections) total_connections = num;
        }
        Room *r = find_room_by_id(place);
        if (strcmp(action, "connect") == 0) {
            update_known_player(actor, r);
        } else if (strcmp(action, "go") == 0 || strcmp(action, "arrive") == 0) {
            if (r) update_known_player(actor, r);
        } else if (strcmp(action, "take") == 0) {
            Object *obj = find_object_by_name(data ? data : "");
            if (!obj) { add_object(data, data, "An unknown object.", NULL, actor); }
            else { 
                obj->room = NULL; 
                if (obj->owner) str_free(obj->owner);
                obj->owner = str_dup(actor); 
            }
        } else if (strcmp(action, "drop") == 0) {
            Object *obj = find_object_by_name(data ? data : "");
            if (obj && r) { 
                obj->room = r; 
                str_free(obj->owner);
                obj->owner = str_dup(""); 
            }
        } else if (strcmp(action, "write_note") == 0) {
            if (r) add_note(next_note_id, data, actor, r);
        } else if (strcmp(action, "erase_note") == 0) {
            remove_note(atoi(data));
        } else if (strcmp(action, "setname") == 0) {
            update_known_player(data, r);
        } else if (strcmp(action, "create") == 0) {
            if (r && data) {
                char *name = strtok(data, "|");
                char *desc = strtok(NULL, "|");
                if (name && desc) {
                    trim_whitespace(name);
                    trim_whitespace(desc);
                    Object *obj = &objects[object_count++];
                    init_object(obj);
                    char idbuf[32];
                    snprintf(idbuf, sizeof(idbuf), "obj_%d", object_count);
                    obj->id = str_dup(idbuf);
                    obj->name = str_dup(name);
                    obj->description = str_dup(desc);
                    obj->program = str_dup("");
                    obj->room = r;
                    obj->owner = str_dup("");
                    obj->var_count = 0;
                }
            }
        } else if (strcmp(action, "program") == 0) {
            if (r && data) {
                char *name = strtok(data, "|");
                char *code = strtok(NULL, "|");
                if (name && code) {
                    trim_whitespace(name);
                    trim_whitespace(code);
                    Object *obj = find_object_by_name(name);
                    if (obj) {
                        str_free(obj->program);
                        obj->program = str_dup(code);
                    }
                }
            }
        } else if (strcmp(action, "delete") == 0) {
            Object *obj = find_object_by_name(data);
            if (obj) {
                int idx = obj - objects;
                free_object(obj);
                memmove(&objects[idx], &objects[idx+1], (object_count - idx - 1) * sizeof(Object));
                object_count--;
            }
        } else if (strcmp(action, "dig") == 0) {
            if (r && data) {
                char *dir_str = strtok(data, "|");
                char *name = strtok(NULL, "|");
                char *desc = strtok(NULL, "|");
                if (dir_str && name && desc) {
                    trim_whitespace(dir_str);
                    trim_whitespace(name);
                    trim_whitespace(desc);
                    Direction dir = DIR_NONE;
                    for (int i = 0; i < MAX_EXITS; i++) {
                        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
                    }
                    if (dir != DIR_NONE && !r->exits[dir].to && room_count < MAX_ROOMS) {
                        Room *new_room = &world[room_count++];
                        init_room(new_room);
                        char idbuf[32];
                        snprintf(idbuf, sizeof(idbuf), "room_%d", room_count - 1);
                        new_room->id = str_dup(idbuf);
                        new_room->name = str_dup(name);
                        new_room->description = str_dup(desc);
                        r->exits[dir].to = new_room;
                        int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
                        new_room->exits[opp].to = r;
                    }
                }
            }
        } else if (strcmp(action, "door_state") == 0) {
            if (r && data) {
                 char *dir_str = strtok(data, "|");
                 char *state_str = strtok(NULL, "|");
                 if (dir_str && state_str) {
                    trim_whitespace(dir_str);
                    trim_whitespace(state_str);
                    Direction dir = DIR_NONE;
                    for (int i = 0; i < MAX_EXITS; i++) {
                        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
                    }
                    if (dir != DIR_NONE && r->exits[dir].to) {
                        r->exits[dir].has_door = true;
                        r->exits[dir].is_open = (strcmp(state_str, "open") == 0);
                        // Update the other side
                        int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
                        r->exits[dir].to->exits[opp].has_door = true;
                        r->exits[dir].to->exits[opp].is_open = r->exits[dir].is_open;
                    }
                 }
            }
        } else if (strcmp(action, "link") == 0) {
            if (r && data) {
                char *target_name = strtok(data, "|");
                char *dir_str = strtok(NULL, "|");
                if (target_name && dir_str) {
                    trim_whitespace(target_name);
                    trim_whitespace(dir_str);
                    Direction dir = DIR_NONE;
                    for (int i = 0; i < MAX_EXITS; i++) {
                        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
                    }
                    Room *target = find_room_by_name(target_name);
                    if (dir != DIR_NONE && target && !r->exits[dir].to) {
                         r->exits[dir].to = target;
                         int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
                         target->exits[opp].to = r;
                    }
                }
            }
        }
    }
    is_replaying = false;
    fclose(f);
    printf("Replay complete. Connections: %d, Rooms: %d, Objects: %d\n", total_connections, room_count, object_count);
}
