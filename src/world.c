#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "world.h"
#include "common.h"
#include "object.h"
#include "parser.h"
#include "log.h"

Room world[MAX_ROOMS];
int room_count = 0;

const char* direction_names[] = { "north", "south", "east", "west" };
const char* direction_opposites[] = { "south", "north", "west", "east" };

void init_room(Room *r) {
    r->id = NULL;
    r->name = NULL;
    r->description = NULL;
    memset(r->exits, 0, sizeof(r->exits));
    memset(r->last_say, 0, sizeof(r->last_say));
    r->last_say_id = 0;
}

void free_room(Room *r) {
    if (!r) return;
    str_free(r->id);
    str_free(r->name);
    str_free(r->description);
    r->id = r->name = r->description = NULL;
}

int world_hour = 12;
char* world_weather = "sunny";

void init_world() {
    if (room_count > 0) return;

    // Define room names and descriptions in a 4x4 grid
    const char *ids[] = {
        "mystic_peaks", "north_trail", "watchtower", "eastern_pass",
        "whispering_woods", "village_square", "smithy", "merchant_row",
        "overgrown_path", "dusty_road", "wheat_field", "orchard",
        "graveyard", "south_gate", "riverbank", "fisherman_hut"
    };
    const char *names[] = {
        "Mystic Peaks", "North Trail", "Old Watchtower", "Eastern Pass",
        "Whispering Woods", "Village Square", "Smithy", "Merchant’s Row",
        "Overgrown Path", "Dusty Road", "Wheat Field", "The Orchard",
        "Silent Graveyard", "South Gate", "Riverbank", "Fisherman’s Hut"
    };
    const char *descs[] = {
        "High, snow-capped peaks with air so thin it's hard to breathe.",
        "A winding trail leading down from the mountains to the valley.",
        "A crumbling stone tower overlooking the entire village.",
        "A rocky pass leading to lands to the far east.",
        "Dark, dense woods where the wind sounds like voices.",
        "A bustling stone square with a grand fountain in the middle.",
        "Heat emanates from the forge. Hammers ring on anvils.",
        "Stalls and shops line this busy stone street.",
        "A path choked with vines and thorns, leading into the wilds.",
        "A dry, traveled road leading through the heart of the village.",
        "Golden wheat sways in the wind as far as the eye can see.",
        "Rows of apple and cherry trees heavy with sweet fruit.",
        "An old, quiet place where history rests under grey stones.",
        "The main entrance to the village, guarded by wooden gates.",
        "A peaceful bank where the river flows slowly to the south.",
        "A modest hut smells of salt and dried fish."
    };

    // Create rooms
    for (int i = 0; i < 16; i++) {
        init_room(&world[i]);
        world[i].id = str_dup(ids[i]);
        world[i].name = str_dup(names[i]);
        world[i].description = str_dup(descs[i]);
    }
    room_count = 16;

    // Link rooms in 4x4 grid
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            int idx = r * 4 + c;
            // North
            if (r > 0) world[idx].exits[DIR_NORTH].to = &world[(r-1)*4 + c];
            // South
            if (r < 3) world[idx].exits[DIR_SOUTH].to = &world[(r+1)*4 + c];
            // West
            if (c > 0) world[idx].exits[DIR_WEST].to = &world[r*4 + (c-1)];
            // East
            if (c < 3) world[idx].exits[DIR_EAST].to = &world[r*4 + (c+1)];
        }
    }

    // Add some initial doors
    // Village Square (1,1) <-> Smithy (1,2)
    Room *village_square = find_room_by_id("village_square");
    Room *smithy = find_room_by_id("smithy");
    if (village_square && smithy) {
        village_square->exits[DIR_EAST].has_door = true;
        village_square->exits[DIR_EAST].is_open = false;
        smithy->exits[DIR_WEST].has_door = true;
        smithy->exits[DIR_WEST].is_open = false;
    }
}

Room* find_room_by_id(const char* id) {
    if (!id) return NULL;
    for (int i = 0; i < room_count; i++) {
        if (world[i].id && strcmp(world[i].id, id) == 0) return &world[i];
    }
    return NULL;
}

Room* find_room_by_name(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < room_count; i++) {
        if (world[i].name && strcasecmp(world[i].name, name) == 0) return &world[i];
    }
    return NULL;
}

void update_world() {
    static int tick_counter = 0;
    tick_counter++;

    // Increment time every 60 ticks (approx 1 minute)
    if (tick_counter % 60 == 0) {
        world_hour = (world_hour + 1) % 24;
        
        // Random weather change every few hours
        if (world_hour % 4 == 0) {
            const char* weathers[] = { "sunny", "cloudy", "rainy", "foggy", "windy" };
            world_weather = (char*)weathers[rand() % 5];
        }
    }

    for (int i = 0; i < object_count; i++) {
        Object *obj = &objects[i];
        
        // 1. Sprout Growth Logic
        if (obj->name && strcmp(obj->name, "sprout") == 0) {
            char growth_str[128];
            int growth = 0;
            if (get_variable(obj, "growth", growth_str)) growth = atoi(growth_str);
            growth++;
            
            if (growth >= 30) {
                str_free(obj->id); str_free(obj->name); str_free(obj->description);
                obj->id = str_dup("bush");
                obj->name = str_dup("berry bush");
                obj->description = str_dup("A wild berry bush with juicy-looking berries.");
                log_event("system", (obj->room ? obj->room->id : "unknown"), "grow", obj->id);
                if (obj->room) broadcast_to_room(NULL, obj->room, "\r\nA sprout matures into a berry bush.\r\n> ");
            } else {
                snprintf(growth_str, sizeof(growth_str), "%d", growth);
                set_variable(obj, "growth", growth_str);
            }
        }

        // 2. Autonomous Program Execution (The "Tick")
        // Run programs every 10 ticks for better performance, or every tick for responsiveness?
        // Let's do every 10 ticks (approx every 10 seconds).
        if (tick_counter % 10 == 0 && obj->program && obj->program[0] != '\0') {
            interpret_tinystack(NULL, obj->program, obj, NULL);
        }
    }
}
