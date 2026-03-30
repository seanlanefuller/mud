#ifndef WORLD_H
#define WORLD_H

#include <stdbool.h>

#define MAX_ROOMS 1024
#define MAX_EXITS 4

typedef struct Exit {
    struct Room *to;
    bool has_door;
    bool is_open;
} Exit;

typedef enum {
    DIR_NORTH = 0,
    DIR_SOUTH,
    DIR_EAST,
    DIR_WEST,
    DIR_NONE = -1
} Direction;

extern const char* direction_names[];
extern const char* direction_opposites[];

typedef struct Room {
    char *id;           // dynamically allocated
    char *name;         // dynamically allocated
    char *description;  // dynamically allocated
    Exit exits[MAX_EXITS];
    char last_say[512];
    int last_say_id;
} Room;

extern Room world[MAX_ROOMS];
extern int room_count;

void init_room(Room *r);
void free_room(Room *r);
void init_world();
Room* find_room_by_id(const char* id);
Room* find_room_by_name(const char *name);
void update_world();

#endif
