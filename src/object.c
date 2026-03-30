#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "object.h"
#include "parser.h"

Object objects[MAX_OBJECTS];
int object_count = 0;

void init_var(Var *v) {
    if (!v) return;
    v->name = NULL;
    v->value = NULL;
}

void free_var(Var *v) {
    if (!v) return;
    str_free(v->name);
    str_free(v->value);
    v->name = v->value = NULL;
}

void init_object(Object *obj) {
    if (!obj) return;
    obj->id = NULL;
    obj->name = NULL;
    obj->description = NULL;
    obj->room = NULL;
    obj->owner = NULL;
    obj->program = NULL;
    for (int i = 0; i < MAX_VARS; i++) init_var(&obj->vars[i]);
    obj->var_count = 0;
    
    // Persistent stack
    obj->sp = 0;
    for (int i = 0; i < TINYSTACK_STACK_SIZE; i++) {
        obj->stack[i].type = VAL_INT;
        obj->stack[i].i = 0;
    }
}

void free_object(Object *obj) {
    if (!obj) return;
    str_free(obj->id);
    str_free(obj->name);
    str_free(obj->description);
    str_free(obj->owner);
    str_free(obj->program);
    for (int i = 0; i < MAX_VARS; i++) free_var(&obj->vars[i]);
    for (int i = 0; i < TINYSTACK_STACK_SIZE; i++) {
        if (obj->stack[i].type == VAL_STRING && obj->stack[i].s) {
            str_free(obj->stack[i].s);
        }
        obj->stack[i].type = VAL_INT;
        obj->stack[i].i = 0;
    }
    obj->id = obj->name = obj->description = obj->owner = obj->program = NULL;
}

void init_objects() {
    // 1. Village Square (B2)
    Room *square = find_room_by_id("village_square");
    add_object("fountain", "Magic Fountain", "A grand stone fountain with shimmering water.", square, "");
    Object *fnt = find_object_by_id("fountain");
    if (fnt) fnt->program = str_dup("sense_weather push \"The water looks \" swap concat push \" today.\" concat say 5 random_item say \"shimmering calm crystal-clear rippling glowing\" random_item say");

    add_object("crier", "Town Crier", "An energetic man in a red coat, ringing a bell.", square, "");
    Object *cr = find_object_by_id("crier");
    if (cr) cr->program = str_dup("sense_time load \"last_shout\" neq if sense_time store \"last_shout\" push \"Hear ye, hear ye! It is now the hour of \" sense_time itoa concat say end");

    // 2. Village Trail (A2)
    Room *trail = find_room_by_id("north_trail");
    add_object("sign", "Smart Sign", "A wooden sign that seems to track travelers.", trail, "");
    Object *sn = find_object_by_id("sign");
    if (sn) sn->program = str_dup("load \"visitors\" push 1 add store \"visitors\" push \"Travelers seen: \" load \"visitors\" itoa concat say");

    // 3. Smithy (B3)
    Room *smithy = find_room_by_id("smithy");
    add_object("dummy", "Practice Dummy", "A straw-filled dummy for combat practice.", smithy, "");
    Object *dm = find_object_by_id("dummy");
    if (dm) dm->program = str_dup("load \"hits\" push 1 add store \"hits\" push \"Ouch! That's \" load \"hits\" itoa concat push \" hits so far!\" concat say");

    // 4. Silent Graveyard (D1)
    Room *grave = find_room_by_id("graveyard");
    add_object("crow", "Talking Crow", "A pitch-black crow perched on a headstone.", grave, "");
    Object *cw = find_object_by_id("crow");
    if (cw) cw->program = str_dup("push \"Nevermore! Caw! Shiny! Silver! Bones!\" random_item say");

    // 5. Old Watchtower (A3)
    Room *tower = find_room_by_id("watchtower");
    add_object("rooster", "Weather Rooster", "A spinning golden rooster atop the tower.", tower, "");
    Object *rst = find_object_by_id("rooster");
    if (rst) rst->program = str_dup("push \"The wind is \" sense_weather concat say");

    // 6. Flora & Notes
    Room *orchard = find_room_by_id("orchard");
    add_object("apple_tree", "apple tree", "A sturdy tree loaded with red apples.", orchard, "");
    add_object("sprout1", "sprout", "A tiny green shoot breaking through the soil.", orchard, "");
    set_variable(find_object_by_id("sprout1"), "growth", "10");
    // 7. Mystic Peaks (A1)
    Room *peaks = find_room_by_id("mystic_peaks");
    add_object("wand", "Wand of Zapping", "A slender willow branch that crackles with blue sparks.", peaks, "");
    Object *wnd = find_object_by_id("wand");
    if (wnd) wnd->program = str_dup("sense_user \"none\" neq if \"Zap! You feel a tingle from the wand, \" sense_user concat say end");

    Room *woods = find_room_by_id("whispering_woods");
    add_object("pine1", "pine tree", "A tall, dark pine tree.", woods, "");
    add_object("bush1", "wild bush", "A thorny bush with a few blue berries.", woods, "");

    Room *field = find_room_by_id("wheat_field");
    add_object("wheat1", "wheat sprout", "A young stalk of golden wheat.", field, "");
    set_variable(find_object_by_id("wheat1"), "growth", "5");

    // 8. Traveling NPC
    Room *v_square = find_room_by_id("village_square");
    add_object("bard", "Traveling Bard", "A musician with a lute and a colorful cloak, drifting through the village.", v_square, "");
    Object *brd = find_object_by_id("bard");
    if (brd) brd->program = str_dup("sense_players \"none\" neq if sense_players foreach \"Greetings, \" swap concat \"!\" concat say end end sense_exits random_item mud_go");

    // 9. Reactive NPC
    Room *orchard_rm = find_room_by_id("orchard");
    add_object("parrot", "Chatty Parrot", "A vibrant parrot with feathers of every color, watching intently.", orchard_rm, "");
    Object *prt = find_object_by_id("parrot");
    if (prt) prt->program = str_dup("sense_say_id load \"last_id\" neq if sense_say_id store \"last_id\" sense_say \"none\" neq if sense_say \"Squawk! \" swap concat say end end");

    // Add some notes for lore
    extern void add_note(int id, const char *text, const char *author, Room *room);
    add_note(1, "The peaks are dangerous in a storm.", "Elder", find_room_by_id("mystic_peaks"));
    add_note(2, "Beware the voices in the whispering woods.", "Traveler", woods);
    add_note(3, "The fisherman's hut has the best bait.", "Local", find_room_by_id("riverbank"));
}

Object* find_object_by_id(const char *id) {
    if (!id) return NULL;
    for (int i = 0; i < object_count; i++) {
        if (objects[i].id && strcmp(objects[i].id, id) == 0) return &objects[i];
    }
    return NULL;
}

Object* find_object_by_name(const char *name) {
    if (!name) return NULL;
    for (int i = 0; i < object_count; i++) {
        if ((objects[i].name && strcasecmp(objects[i].name, name) == 0) ||
            (objects[i].id && strcasecmp(objects[i].id, name) == 0)) return &objects[i];
    }
    return NULL;
}

void add_object(const char *id, const char *name, const char *desc, Room *room, const char *owner) {
    if (object_count >= MAX_OBJECTS) return;
    Object *obj = find_object_by_id(id);
    if (!obj) {
        obj = &objects[object_count++];
        init_object(obj);
        obj->id = str_dup(id);
    }
    
    // Free existing if re-adding
    str_free(obj->name);
    str_free(obj->description);
    str_free(obj->owner);
    
    obj->name = str_dup(name);
    obj->description = str_dup(desc);
    if (!obj->program) obj->program = str_dup("");
    obj->room = room;
    if (owner && *owner) obj->owner = str_dup(owner);
    else obj->owner = str_dup("");
}

void set_variable(Object *obj, const char *name, const char *value) {
    if (!obj || !name || !value) return;
    for (int i = 0; i < obj->var_count; i++) {
        if (obj->vars[i].name && strcmp(obj->vars[i].name, name) == 0) {
            str_free(obj->vars[i].value);
            obj->vars[i].value = str_dup(value);
            return;
        }
    }
    if (obj->var_count < MAX_VARS) {
        init_var(&obj->vars[obj->var_count]);
        obj->vars[obj->var_count].name = str_dup(name);
        obj->vars[obj->var_count].value = str_dup(value);
        obj->var_count++;
    }
}

bool get_variable(Object *obj, const char *name, char *out_value) {
    if (!obj || !name || !out_value) return false;
    for (int i = 0; i < obj->var_count; i++) {
        if (obj->vars[i].name && strcmp(obj->vars[i].name, name) == 0) {
            if (obj->vars[i].value) strncpy(out_value, obj->vars[i].value, 128);
            else strncpy(out_value, "0", 128);
            return true;
        }
    }
    return false;
}
