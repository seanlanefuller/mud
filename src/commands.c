#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "commands.h"
#include "world.h"
#include "object.h"
#include "tinystack.h"
#include "log.h"
#include "parser.h"

// Externs for things in main.c
extern Player players[MAX_PLAYERS];
extern int note_count;
extern Note notes[];
extern void add_note(int id, const char *text, const char *author, Room *room);
extern void remove_note(int id);
extern int count_notes_in_room(Room *r);
extern int next_note_id;

void handle_command(Player *p, char *line) {
    extern bool verbose_mode;
    if (verbose_mode) {
        printf("[IN from %s]: %s\n", p->name, line);
        fflush(stdout);
    }
    trim_whitespace(line);
    if (strlen(line) == 0) { send_to_player(p, "> "); return; }
    char original_line[MAX_INPUT];
    strncpy(original_line, line, sizeof(original_line));
    char *verb = line;
    char *arg = strchr(line, ' ');
    if (arg) { *arg = '\0'; arg++; while (isspace(*arg)) arg++; }
    to_lowercase(verb);
    
    // Phase 24: Identity Enforcement
    if (!p->name_set && strcmp(verb, "setname") != 0 && strcmp(verb, "help") != 0 &&
        strcmp(verb, "?") != 0 && strcmp(verb, "whoami") != 0 && strcmp(verb, "quit") != 0) {
        send_to_player(p, "Please use 'setname <name>' before any other commands.\r\n");
        send_to_player(p, "> ");
        return;
    }

    if (strcmp(verb, "look") == 0 || strcmp(verb, "l") == 0) cmd_look(p);
    else if (strcmp(verb, "help") == 0 || strcmp(verb, "?") == 0) {
        if (arg && strcmp(arg, "program") == 0) cmd_help_program(p);
        else cmd_help(p);
    }
    else if (strcmp(verb, "go") == 0) cmd_go(p, arg);
    else if (strcmp(verb, "take") == 0 || strcmp(verb, "get") == 0) cmd_take(p, arg);
    else if (strcmp(verb, "drop") == 0) cmd_drop(p, arg);
    else if (strcmp(verb, "say") == 0) cmd_say(p, arg);
    else if (strcmp(verb, "who") == 0) cmd_who(p);
    else if (strcmp(verb, "inventory") == 0 || strcmp(verb, "i") == 0) cmd_inventory(p);
    else if (strcmp(verb, "write") == 0) {
        if (arg && strncmp(arg, "note ", 5) == 0) cmd_write_note(p, arg + 5);
        else send_to_player(p, "Usage: write note <text>\r\n");
    }
    else if (strcmp(verb, "read") == 0) {
        if (arg && strncmp(arg, "note", 4) == 0) {
            char *id_p = arg + 4;
            while (*id_p && !isdigit(*id_p)) id_p++;
            if (*id_p) cmd_read_note(p, atoi(id_p));
            else send_to_player(p, "Usage: read note <id>\r\n");
        } else send_to_player(p, "Usage: read note <id>\r\n");
    }
    else if (strcmp(verb, "erase") == 0) {
        if (arg && strncmp(arg, "note", 4) == 0) {
            char *id_p = arg + 4;
            while (*id_p && !isdigit(*id_p)) id_p++;
            if (*id_p) cmd_erase_note(p, atoi(id_p));
            else send_to_player(p, "Usage: erase note <id>\r\n");
        } else send_to_player(p, "Usage: erase note <id>\r\n");
    }
    else if (strcmp(verb, "setname") == 0) cmd_setname(p, arg);
    else if (strcmp(verb, "whoami") == 0) cmd_whoami(p);
    else if (strcmp(verb, "dig") == 0) cmd_dig(p, arg);
    else if (strcmp(verb, "create") == 0) cmd_create(p, arg);
    else if (strcmp(verb, "program") == 0) cmd_program(p, arg);
    else if (strcmp(verb, "delete") == 0) cmd_delete(p, arg);
    else if (strcmp(verb, "extract") == 0) cmd_extract(p, arg);
    else if (strcmp(verb, "eat") == 0) cmd_eat(p, arg);
    else if (strcmp(verb, "harvest") == 0) cmd_harvest(p, arg);
    else if (strcmp(verb, "plant") == 0) cmd_plant(p, arg);
    else if (strcmp(verb, "examine") == 0 || strcmp(verb, "ex") == 0) cmd_examine(p, arg);
    else if (strcmp(verb, "link") == 0) cmd_link(p, arg);
    else if (strcmp(verb, "map") == 0) cmd_map(p, arg);
    else if (strcmp(verb, "use") == 0) cmd_use(p, arg);
    else if (strcmp(verb, "open") == 0) cmd_open(p, arg);
    else if (strcmp(verb, "close") == 0) cmd_close(p, arg);
    else if (strcmp(verb, "adddoor") == 0) cmd_adddoor(p, arg);
    else if (strcmp(verb, "setname") == 0) cmd_setname(p, arg);
    else if (strcmp(verb, "whoami") == 0) cmd_whoami(p);
    else if (strcmp(verb, "quit") == 0) {
        log_event(p->name, p->current_room->id, "disconnect", "quit");
        send_to_player(p, "Goodbye!\r\n");
        close(p->fd);
        broadcast_to_room(p, p->current_room, "\r\n%s has disconnected.\r\n", p->name);
        p->fd = -1;
        return;
    }
    else {
        send_to_player(p, "I don't know how to '%s'. Type 'help' for commands.\r\n", verb);
        log_event(p->name, p->current_room->id, "invalid", original_line);
    }
    if (!p->output_capture) send_to_player(p, "> ");
}

void cmd_look(Player *p) {
    Room *r = p->current_room;
    send_to_player(p, "\r\n--- %s ---\r\n%s\r\n\r\n", r->name, r->description);
    send_to_player(p, "You see:\r\n");
    bool found_anything = false;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].fd >= 0 && players[i].current_room == r && &players[i] != p) {
            send_to_player(p, "- %s (player)\r\n", players[i].name);
            found_anything = true;
        }
    }
    for (int i = 0; i < object_count; i++) {
        if (objects[i].room == r) {
            send_to_player(p, "- %s\r\n", objects[i].name);
            found_anything = true;
        }
    }
    if (!found_anything) send_to_player(p, "nothing\r\n");
    bool found_notes = false;
    for (int i = 0; i < note_count; i++) {
        if (notes[i].room == r) {
            if (!found_notes) send_to_player(p, "\r\nNotes here:\r\n");
            send_to_player(p, "- [%d] %s\r\n", notes[i].id, notes[i].text);
            found_notes = true;
        }
    }
    send_to_player(p, "\r\nExits:");
    bool first = true;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (r->exits[i].to) {
            if (r->exits[i].has_door) {
                send_to_player(p, "%s%s (%s door)", first ? " " : ", ", direction_names[i], 
                    r->exits[i].is_open ? "open" : "closed");
            } else {
                send_to_player(p, "%s%s", first ? " " : ", ", direction_names[i]);
            }
            first = false;
        }
    }
    send_to_player(p, "\r\n");
}

void cmd_help(Player *p) {
    send_to_player(p, "\r\nCommands:\r\n");
    send_to_player(p, "  look           - Look at your surroundings\r\n");
    send_to_player(p, "  go <dir>       - Move north, south, east, or west\r\n");
    send_to_player(p, "  say <msg>      - Speak to everyone in the room\r\n");
    send_to_player(p, "  who            - List online players\r\n");
    send_to_player(p, "  take <item>    - Pick up an item\r\n");
    send_to_player(p, "  drop <item>    - Drop an item\r\n");
    send_to_player(p, "  inventory (i)  - Check your carried items\r\n");
    send_to_player(p, "  write note <t> - Write a note in the room\r\n");
    send_to_player(p, "  read note <id> - Read a specific note\r\n");
    send_to_player(p, "  erase note <id>- Erase a note\r\n");
    send_to_player(p, "  setname <name> - Set your player name\r\n");
    send_to_player(p, "  whoami         - Check your status\r\n");
    send_to_player(p, "  dig <dir> | <name> | <desc>\r\n");
    send_to_player(p, "  create | <name> | <desc> - Create a new object\r\n");
    send_to_player(p, "  program | <name> | <code> - Add/update program to an object\r\n");
    send_to_player(p, "  delete <name>  - Delete an object\r\n");
    send_to_player(p, "  eat <item>     - Consume food to restore hunger\r\n");
    send_to_player(p, "  extract <berry>- Extract a seed from a berry\r\n");
    send_to_player(p, "  harvest <p>    - Collect food from a bush/tree\r\n");
    send_to_player(p, "  plant <seed>   - Plant a seed in the ground\r\n");
    send_to_player(p, "  examine <obj>  - View detailed description\r\n");
    send_to_player(p, "  link | <name> | <dir> - Connect existing room\r\n");
    send_to_player(p, "  map            - Show nearby rooms\r\n");
    send_to_player(p, "  use <obj>      - Execute object program\r\n");
    send_to_player(p, "  open <dir>     - Open a door in a direction\r\n");
    send_to_player(p, "  close <dir>    - Close a door in a direction\r\n");
    send_to_player(p, "  adddoor <dir>   - Create a door at an existing exit\r\n");
    send_to_player(p, "  help program   - Show TinyStack language spec\r\n");
    send_to_player(p, "  quit           - Leave the world\r\n");
    send_to_player(p, "\r\nYou are: %s\r\n", role_names[p->role]);
}

void cmd_go(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Go where?\r\n"); return; }
     Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "I don't understand that direction.\r\n"); return; }
    Room *old_room = p->current_room;
    Exit *ex = &old_room->exits[dir];
    if (ex->to) {
        if (ex->has_door && !ex->is_open) {
            send_to_player(p, "The door to the %s is closed.\r\n", direction_names[dir]);
            return;
        }
        log_event(p->name, old_room->id, "go", direction_names[dir]);
        broadcast_to_room(p, old_room, "\r\n%s leaves %s.\r\n", p->name, direction_names[dir]);
        p->current_room = ex->to;
        log_event(p->name, ex->to->id, "arrive", direction_opposites[dir]);
        broadcast_to_room(p, p->current_room, "\r\n%s enters from the %s.\r\n", p->name, direction_opposites[dir]);
        send_to_player(p, "You go %s.\r\n", direction_names[dir]);
        cmd_look(p);
    } else {
        send_to_player(p, "You can't go that way.\r\n");
        log_event(p->name, old_room->id, "invalid", arg);
    }
}

void cmd_take(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Take what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (obj && obj->room == p->current_room) {
        obj->room = NULL;
        str_free(obj->owner);
        obj->owner = str_dup(p->name);
        log_event(p->name, p->current_room->id, "take", obj->name);
        send_to_player(p, "You take the %s.\r\n", obj->name);
        broadcast_to_room(p, p->current_room, "\r\n%s takes %s.\r\n", p->name, obj->name);
    } else {
        send_to_player(p, "You don't see that.\r\n");
    }
}

void cmd_drop(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Drop what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (obj && obj->owner && strcmp(obj->owner, p->name) == 0) {
        obj->room = p->current_room;
        str_free(obj->owner);
        obj->owner = str_dup("");
        log_event(p->name, p->current_room->id, "drop", obj->name);
        send_to_player(p, "You drop the %s.\r\n", obj->name);
        broadcast_to_room(p, p->current_room, "\r\n%s drops %s.\r\n", p->name, obj->name);
    } else {
        send_to_player(p, "You don't have that.\r\n");
    }
}

void cmd_inventory(Player *p) {
    send_to_player(p, "You are carrying:\r\n");
    bool empty = true;
    for (int i = 0; i < object_count; i++) {
        if (objects[i].owner && strcmp(objects[i].owner, p->name) == 0) {
            send_to_player(p, "- %s\r\n", objects[i].name);
            empty = false;
        }
    }
    if (empty) send_to_player(p, "nothing.\r\n");
}

void handle_autonomous_command(Object *obj, char *line) {
    if (!obj || !line || !obj->room) return;
    trim_whitespace(line);
    char *verb = line;
    char *arg = strchr(line, ' ');
    if (arg) { *arg = '\0'; arg++; while (isspace(*arg)) arg++; }
    to_lowercase(verb);

    if (strcmp(verb, "go") == 0) {
        Direction dir = DIR_NONE;
        for (int i = 0; i < MAX_EXITS; i++) {
            if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
        }
        if (dir != DIR_NONE) {
            Exit *ex = &obj->room->exits[dir];
            if (ex->to) {
                if (ex->has_door && !ex->is_open) {
                    // Logic for automated door opening could go here, or just fail
                    return;
                }
                log_event(obj->name, obj->room->id, "go", direction_names[dir]);
                obj->room = ex->to;
                log_event(obj->name, ex->to->id, "arrive", direction_opposites[dir]);
            }
        }
    }
    else if (strcmp(verb, "open") == 0) {
        Direction dir = DIR_NONE;
        for (int i = 0; i < MAX_EXITS; i++) {
            if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
        }
        if (dir != DIR_NONE) {
            Exit *ex = &obj->room->exits[dir];
            if (ex->to && ex->has_door && !ex->is_open) {
                ex->is_open = true;
                Direction opp = (Direction)0;
                if (dir == DIR_NORTH) opp = DIR_SOUTH;
                else if (dir == DIR_SOUTH) opp = DIR_NORTH;
                else if (dir == DIR_EAST) opp = DIR_WEST;
                else if (dir == DIR_WEST) opp = DIR_EAST;
                ex->to->exits[opp].is_open = true;
                char log_buf[64];
                snprintf(log_buf, sizeof(log_buf), "%s | open", direction_names[dir]);
                log_event(obj->name, obj->room->id, "door_state", log_buf);
                broadcast_to_room(NULL, obj->room, "\r\n%s opens the door to the %s.\r\n", obj->name, direction_names[dir]);
                broadcast_to_room(NULL, ex->to, "\r\nThe door to the %s is opened from the other side.\r\n", direction_opposites[dir]);
            }
        }
    }
    else if (strcmp(verb, "close") == 0) {
        Direction dir = DIR_NONE;
        for (int i = 0; i < MAX_EXITS; i++) {
            if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
        }
        if (dir != DIR_NONE) {
            Exit *ex = &obj->room->exits[dir];
            if (ex->to && ex->has_door && ex->is_open) {
                ex->is_open = false;
                Direction opp = (Direction)0;
                if (dir == DIR_NORTH) opp = DIR_SOUTH;
                else if (dir == DIR_SOUTH) opp = DIR_NORTH;
                else if (dir == DIR_EAST) opp = DIR_WEST;
                else if (dir == DIR_WEST) opp = DIR_EAST;
                ex->to->exits[opp].is_open = false;
                char log_buf[64];
                snprintf(log_buf, sizeof(log_buf), "%s | closed", direction_names[dir]);
                log_event(obj->name, obj->room->id, "door_state", log_buf);
                broadcast_to_room(NULL, obj->room, "\r\n%s closes the door to the %s.\r\n", obj->name, direction_names[dir]);
                broadcast_to_room(NULL, ex->to, "\r\nThe door to the %s is closed from the other side.\r\n", direction_opposites[dir]);
            }
        }
    }
    else if (strcmp(verb, "say") == 0) {
        if (!arg) return;
        strncpy(obj->room->last_say, arg, sizeof(obj->room->last_say)-1);
        obj->room->last_say_id++;
        broadcast_to_room(NULL, obj->room, "\r\n[OBJECT %s] says: %s\r\n> ", obj->name, arg);
    }
}

void cmd_open(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Open what?\r\n"); return; }
    Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "Open in which direction?\r\n"); return; }
    Exit *ex = &p->current_room->exits[dir];
    if (!ex->to || !ex->has_door) {
        send_to_player(p, "There is no door to the %s.\r\n", direction_names[dir]);
        return;
    }
    if (ex->is_open) {
        send_to_player(p, "The door to the %s is already open.\r\n", direction_names[dir]);
        return;
    }
    ex->is_open = true;
    // Update the other side of the door
    Direction opp = (Direction)0;
    if (dir == DIR_NORTH) opp = DIR_SOUTH;
    else if (dir == DIR_SOUTH) opp = DIR_NORTH;
    else if (dir == DIR_EAST) opp = DIR_WEST;
    else if (dir == DIR_WEST) opp = DIR_EAST;
    ex->to->exits[opp].is_open = true;

    char log_buf[64];
    snprintf(log_buf, sizeof(log_buf), "%s | open", direction_names[dir]);
    log_event(p->name, p->current_room->id, "door_state", log_buf);
    send_to_player(p, "You open the door to the %s.\r\n", direction_names[dir]);
    broadcast_to_room(p, p->current_room, "\r\n%s opens the door to the %s.\r\n", p->name, direction_names[dir]);
    broadcast_to_room(NULL, ex->to, "\r\nThe door to the %s is opened from the other side.\r\n", direction_opposites[dir]);
}

void cmd_close(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Close what?\r\n"); return; }
    Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(arg, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "Close in which direction?\r\n"); return; }
    Exit *ex = &p->current_room->exits[dir];
    if (!ex->to || !ex->has_door) {
        send_to_player(p, "There is no door to the %s.\r\n", direction_names[dir]);
        return;
    }
    if (!ex->is_open) {
        send_to_player(p, "The door to the %s is already closed.\r\n", direction_names[dir]);
        return;
    }
    ex->is_open = false;
    // Update the other side of the door
    Direction opp = (Direction)0;
    if (dir == DIR_NORTH) opp = DIR_SOUTH;
    else if (dir == DIR_SOUTH) opp = DIR_NORTH;
    else if (dir == DIR_EAST) opp = DIR_WEST;
    else if (dir == DIR_WEST) opp = DIR_EAST;
    ex->to->exits[opp].is_open = false;

    char log_buf[64];
    snprintf(log_buf, sizeof(log_buf), "%s | closed", direction_names[dir]);
    log_event(p->name, p->current_room->id, "door_state", log_buf);
    send_to_player(p, "You close the door to the %s.\r\n", direction_names[dir]);
    broadcast_to_room(p, p->current_room, "\r\n%s closes the door to the %s.\r\n", p->name, direction_names[dir]);
    broadcast_to_room(NULL, ex->to, "\r\nThe door to the %s is closed from the other side.\r\n", direction_opposites[dir]);
}

void cmd_say(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Say what?\r\n"); return; }
    log_event(p->name, p->current_room->id, "say", arg);
    strncpy(p->current_room->last_say, arg, sizeof(p->current_room->last_say)-1);
    p->current_room->last_say_id++;
    send_to_player(p, "You say: %s\r\n", arg);
    broadcast_to_room(p, p->current_room, "\r\n%s says: %s\r\n", p->name, arg);
}

void cmd_who(Player *p) {
    send_to_player(p, "Players Online:\r\n");
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].fd >= 0) {
            send_to_player(p, "- %s (%s) [%s]\r\n", players[i].name, players[i].current_room->name, role_names[players[i].role]);
        }
    }
}

void cmd_write_note(Player *p, const char *text) {
    if (!text || !*text) { send_to_player(p, "Write what?\r\n"); return; }
    if (note_count >= MAX_NOTES) { send_to_player(p, "The world is full of notes.\r\n"); return; }
    if (count_notes_in_room(p->current_room) >= MAX_NOTES_PER_ROOM) { 
        send_to_player(p, "There are too many notes here.\r\n"); return; 
    }
    int id = next_note_id++;
    add_note(id, text, p->name, p->current_room);
    log_event(p->name, p->current_room->id, "write_note", text);
    send_to_player(p, "You write a note.\r\n");
    broadcast_to_room(p, p->current_room, "\r\n%s writes a note.\r\n", p->name);
}

void cmd_read_note(Player *p, int id) {
    for (int i = 0; i < note_count; i++) {
        if (notes[i].id == id && notes[i].room == p->current_room) {
            send_to_player(p, "[%d] %s\r\nWritten by: %s\r\n", notes[i].id, notes[i].text, notes[i].author);
            return;
        }
    }
    send_to_player(p, "No such note here.\r\n");
}

void cmd_erase_note(Player *p, int id) {
    for (int i = 0; i < note_count; i++) {
        if (notes[i].id == id && notes[i].room == p->current_room) {
            char data[16];
            snprintf(data, sizeof(data), "%d", id);
            log_event(p->name, p->current_room->id, "erase_note", data);
            remove_note(id);
            send_to_player(p, "You erase a note.\r\n");
            broadcast_to_room(p, p->current_room, "\r\n%s erases a note.\r\n", p->name);
            return;
        }
    }
    send_to_player(p, "No such note here.\r\n");
}

void cmd_setname(Player *p, const char *name) {
    if (!name || !*name) { send_to_player(p, "Usage: setname <name>\r\n"); return; }
    if (strlen(name) > 31) { send_to_player(p, "Name too long.\r\n"); return; }
    for (int i = 0; name[i]; i++) {
        if (!isalnum(name[i])) { send_to_player(p, "Names must be alphanumeric.\r\n"); return; }
    }
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].fd >= 0 && &players[i] != p && strcmp(players[i].name, name) == 0) {
            send_to_player(p, "That name is already in use. Please use 'setname <name>' with a different name.\r\n");
            return;
        }
    }
    char *old_name = str_dup(p->name);
    str_free(p->name);
    p->name = str_dup(name);
    p->name_set = true;  // Phase 24
    log_event(p->name, p->current_room->id, "setname", p->name);
    send_to_player(p, "You are now known as %s.\r\n", p->name);
    broadcast_to_room(p, p->current_room, "\r\n%s is now known as %s.\r\n", old_name, p->name);
    str_free(old_name);
}

void cmd_whoami(Player *p) {
    send_to_player(p, "You are %s (%s)\r\n", p->name, role_names[p->role]);
}

void cmd_dig(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Usage: dig <direction> | <name> | <description>\r\n"); return; }
    char buf[MAX_INPUT];
    strncpy(buf, arg, MAX_INPUT);
    buf[MAX_INPUT - 1] = '\0';
    char *dir_str = strtok(buf, "|");
    char *name = strtok(NULL, "|");
    char *desc = strtok(NULL, "|");
    if (!dir_str || !name || !desc) { send_to_player(p, "Invalid format. Use | to separate fields.\r\n"); return; }
    trim_whitespace(dir_str);
    to_lowercase(dir_str);
    trim_whitespace(name);
    trim_whitespace(desc);
    Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "Invalid direction.\r\n"); return; }
    if (p->current_room->exits[dir].to) { send_to_player(p, "You cannot dig that way.\r\n"); return; }
    if (find_room_by_name(name)) { 
        send_to_player(p, "Invalid: Name already in use.\r\n"); 
        return; 
    }
    if (room_count >= MAX_ROOMS) { send_to_player(p, "The world is at its max size.\r\n"); return; }
    Room *new_room = &world[room_count++];
    init_room(new_room);
    char idbuf[32];
    snprintf(idbuf, sizeof(idbuf), "room_%d", room_count - 1);
    new_room->id = str_dup(idbuf);
    new_room->name = str_dup(name);
    new_room->description = str_dup(desc);
    p->current_room->exits[dir].to = new_room;
    int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
    new_room->exits[opp].to = p->current_room;
    char log_data_buf[512];
    snprintf(log_data_buf, 512, "%s | %s | %s", direction_names[dir], name, desc);
    log_event(p->name, p->current_room->id, "dig", log_data_buf);
    send_to_player(p, "You dig %s.\r\n", direction_names[dir]);
    p->current_room = new_room;
    cmd_look(p);
}

void cmd_create(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Usage: create | <name> | <description>\r\n"); return; }
    char buf[MAX_INPUT];
    strncpy(buf, arg, MAX_INPUT - 1);
    buf[MAX_INPUT - 1] = '\0';
    char *name = strtok(buf, "|");
    char *desc = strtok(NULL, "|");
    if (!name || !desc) { send_to_player(p, "Usage: create | <name> | <description>\r\n"); return; }
    trim_whitespace(name);
    trim_whitespace(desc);
    if (find_object_by_name(name)) {
        send_to_player(p, "An object with that name already exists.\r\n");
        return;
    }
    if (object_count >= MAX_OBJECTS) { send_to_player(p, "World object limit reached.\r\n"); return; }
    Object *obj = &objects[object_count++];
    init_object(obj);
    char idbuf[32];
    snprintf(idbuf, sizeof(idbuf), "obj_%d", object_count);
    obj->id = str_dup(idbuf);
    obj->name = str_dup(name);
    obj->description = str_dup(desc);
    obj->program = str_dup("");
    obj->room = p->current_room;
    obj->owner = str_dup("");
    obj->var_count = 0;
    char log_data_buf[512];
    snprintf(log_data_buf, sizeof(log_data_buf), "%s | %s", name, desc);
    log_event(p->name, p->current_room->id, "create", log_data_buf);
    send_to_player(p, "You create an object: %s\r\n", name);
    broadcast_to_room(p, p->current_room, "\r\n%s creates an object: %s\r\n", p->name, name);
}

void cmd_program(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Usage: program | <name> | <code>\r\n"); return; }
    char buf[MAX_INPUT];
    strncpy(buf, arg, MAX_INPUT - 1);
    buf[MAX_INPUT - 1] = '\0';
    char *name = strtok(buf, "|");
    char *code = strtok(NULL, "|");
    if (!name || !code) { send_to_player(p, "Usage: program | <name> | <code>\r\n"); return; }
    trim_whitespace(name);
    trim_whitespace(code);
    Object *obj = find_object_by_name(name);
    if (!obj || (obj->room != p->current_room && obj->owner && strcmp(obj->owner, p->name) != 0)) {
        send_to_player(p, "Object not found here.\r\n"); return;
    }
    str_free(obj->program);
    obj->program = str_dup(code);
    char log_data_buf[MAX_INPUT];
    snprintf(log_data_buf, sizeof(log_data_buf), "%s | %s", name, code);
    log_event(p->name, p->current_room->id, "program", log_data_buf);
    send_to_player(p, "Program for %s updated.\r\n", name);
}

void cmd_delete(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Delete what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (!obj || (obj->room != p->current_room && obj->owner && strcmp(obj->owner, p->name) != 0)) {
        send_to_player(p, "Object not found here.\r\n"); return;
    }
    log_event(p->name, p->current_room->id, "delete", obj->name);
    send_to_player(p, "You delete the object: %s\r\n", obj->name);
    broadcast_to_room(p, p->current_room, "\r\n%s deletes the object: %s\r\n", p->name, obj->name);
    int idx = obj - objects;
    if (idx < object_count - 1) {
        memmove(&objects[idx], &objects[idx + 1], (object_count - idx - 1) * sizeof(Object));
    }
    object_count--;
}

void cmd_eat(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Eat what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (obj && obj->owner && strcmp(obj->owner, p->name) == 0) {
        const char *edible[] = {"berry", "mushroom", "apple", "fruit", "meal", "bread", "food"};
        bool is_food = false;
        for (int i = 0; i < 7; i++) {
            if (strstr(obj->name, edible[i])) { is_food = true; break; }
        }
        if (is_food) {
            log_event(p->name, p->current_room->id, "eat", obj->id);
            send_to_player(p, "You eat the %s. It tastes good!\r\n", obj->name);
            broadcast_to_room(p, p->current_room, "\r\n%s eats a %s.\r\n", p->name, obj->name);
            
            // 25% chance to get a seed from a berry
            if (strstr(obj->name, "berry") && (rand() % 4 == 0)) {
                if (object_count < MAX_OBJECTS) {
                    add_object("berry seed", "berry seed", "A small, hard berry seed.", NULL, p->name);
                    send_to_player(p, "You found a seed in the %s!\r\n", obj->name);
                }
            }
            
            int idx = obj - objects;
            memmove(&objects[idx], &objects[idx+1], (object_count - idx - 1) * sizeof(Object));
            object_count--;
        } else {
            send_to_player(p, "You can't eat that!\r\n");
        }
    } else {
        send_to_player(p, "You don't have that.\r\n");
    }
}

void cmd_harvest(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Harvest from what?\r\n"); return; }
    Object *target = find_object_by_name(arg);
    if (target && target->room == p->current_room) {
        if (strstr(target->name, "bush") || strstr(target->name, "tree") || strstr(target->name, "plant")) {
            if (object_count >= MAX_OBJECTS) { send_to_player(p, "World is full.\r\n"); return; }
            add_object("berry", "berry", "A juicy forest berry.", p->current_room, "");
            log_event(p->name, p->current_room->id, "harvest", target->id);
            send_to_player(p, "You harvest some berries from the %s.\r\n", target->name);
            broadcast_to_room(p, p->current_room, "\r\n%s harvests some berries.\r\n", p->name);
        } else {
            send_to_player(p, "You can't harvest anything from that.\r\n");
        }
    } else {
        send_to_player(p, "You don't see that here.\r\n");
    }
}

void cmd_plant(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Plant what?\r\n"); return; }
    Object *seed = find_object_by_name(arg);
    if (seed && seed->owner && strcmp(seed->owner, p->name) == 0 && strstr(seed->name, "seed")) {
        if (object_count >= MAX_OBJECTS) { send_to_player(p, "World is full.\r\n"); return; }
        add_object("sprout", "sprout", "A small green sprout growing from the ground.", p->current_room, "");
        log_event(p->name, p->current_room->id, "plant", seed->id);
        send_to_player(p, "You plant the %s in the ground.\r\n", seed->name);
        broadcast_to_room(p, p->current_room, "\r\n%s plants a seed.\r\n", p->name);
        int idx = seed - objects;
        memmove(&objects[idx], &objects[idx+1], (object_count - idx - 1) * sizeof(Object));
        object_count--;
    } else {
        send_to_player(p, "You don't have a seed to plant.\r\n");
    }
}

void cmd_extract(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Extract from what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (obj && obj->owner && strcmp(obj->owner, p->name) == 0 && strstr(obj->name, "berry")) {
        if (object_count >= MAX_OBJECTS) { send_to_player(p, "World is full.\r\n"); return; }
        
        // Remove the berry
        int idx = obj - objects;
        memmove(&objects[idx], &objects[idx+1], (object_count - idx - 1) * sizeof(Object));
        object_count--;
        
        // Add the seed
        add_object("berry seed", "berry seed", "A small, hard berry seed.", NULL, p->name);
        
        log_event(p->name, p->current_room->id, "extract_seed", "berry");
        send_to_player(p, "You carefully extract a seed from the berry.\r\n");
        broadcast_to_room(p, p->current_room, "\r\n%s extracts a seed from a berry.\r\n", p->name);
    } else {
        send_to_player(p, "You don't have a berry to extract from.\r\n");
    }
}

void cmd_examine(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Examine what?\r\n"); return; }
    Object *obj = find_object_by_name(arg);
    if (obj && (obj->room == p->current_room || (obj->owner && strcmp(obj->owner, p->name) == 0))) {
        send_to_player(p, "--- %s ---\r\n%s\r\n", obj->name, obj->description);
        if (obj->program && strlen(obj->program) > 0) {
            send_to_player(p, "Program Code: %s\r\n", obj->program);
        }
    } else {
        send_to_player(p, "You don't see that here.\r\n");
    }
}

void cmd_link(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Usage: link | <room_name> | <direction>\r\n"); return; }
    char buf[MAX_INPUT];
    strncpy(buf, arg, MAX_INPUT);
    buf[MAX_INPUT-1] = '\0';
    char *target_name = strtok(buf, "|");
    char *dir_str = strtok(NULL, "|");
    if (!target_name || !dir_str) { send_to_player(p, "Invalid format. Use | to separate fields.\r\n"); return; }
    trim_whitespace(target_name);
    trim_whitespace(dir_str);
    to_lowercase(dir_str);
    Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "Invalid direction.\r\n"); return; }
    if (p->current_room->exits[dir].to) { send_to_player(p, "That exit is already occupied.\r\n"); return; }
    Room *target = find_room_by_name(target_name);
    if (!target) { send_to_player(p, "Invalid: Room does not exist.\r\n"); return; }
    if (target == p->current_room) { send_to_player(p, "You cannot link a room to itself.\r\n"); return; }
    int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
    if (target->exits[opp].to) { send_to_player(p, "Target room exit is occupied.\r\n"); return; }
    p->current_room->exits[dir].to = target;
    target->exits[opp].to = p->current_room;
    char log_data_buf[512];
    snprintf(log_data_buf, 512, "%s | %s", target->name, direction_names[dir]);
    log_event(p->name, p->current_room->id, "link", log_data_buf);
    send_to_player(p, "You link to %s to the %s.\r\n", target->name, direction_names[dir]);
    broadcast_to_room(p, p->current_room, "\r\n%s links a new path to %s.\r\n", p->name, target->name);
    cmd_look(p);
}

void cmd_map(Player *p, const char *arg) {
    (void)arg;
    Room *r = p->current_room;
    char n_name[64] = "       .       ";
    char s_name[64] = "       .       ";
    char w_name[64] = "       .       ";
    char e_name[64] = "       .       ";
    if (r->exits[DIR_NORTH].to) snprintf(n_name, 64, "[%.60s]", r->exits[DIR_NORTH].to->name);
    if (r->exits[DIR_SOUTH].to) snprintf(s_name, 64, "[%.60s]", r->exits[DIR_SOUTH].to->name);
    if (r->exits[DIR_WEST].to)  snprintf(w_name, 64, "[%.60s]", r->exits[DIR_WEST].to->name);
    if (r->exits[DIR_EAST].to)  snprintf(e_name, 64, "[%.60s]", r->exits[DIR_EAST].to->name);
    send_to_player(p, "\r\n[LOCAL MAP]\r\n");
    send_to_player(p, "           %s\r\n", n_name);
    send_to_player(p, "                 |\r\n");
    send_to_player(p, "%-15s - YOU - %s\r\n", w_name, e_name);
    send_to_player(p, "                 |\r\n");
    send_to_player(p, "           %s\r\n\r\n", s_name);
}

void cmd_use(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Use what?\r\n"); return; }
    char name[64];
    char args_str[MAX_INPUT] = "";
    const char *space = strchr(arg, ' ');
    if (space) {
        strncpy(name, arg, space - arg);
        name[space - arg] = '\0';
        strncpy(args_str, space + 1, sizeof(args_str) - 1);
    } else {
        strncpy(name, arg, sizeof(name) - 1);
        name[63] = '\0';
    }
    Object *obj = find_object_by_name(name);
    if (obj && (obj->room == p->current_room || (obj->owner && strcmp(obj->owner, p->name) == 0))) {
        if (obj->program && strlen(obj->program) > 0) {
            ExecContext ctx;
            init_exec_context(&ctx);
            char *ptr = args_str;
            while (*ptr && ctx.argc < TINYSTACK_MAX_ARGS) {
                while (*ptr && isspace((unsigned char)*ptr)) ptr++;
                if (!*ptr) break;
                char *start = ptr;
                while (*ptr && !isspace((unsigned char)*ptr)) ptr++;
                int len = ptr - start;
                char temp[128];
                if (len > 127) len = 127;
                strncpy(temp, start, len);
                temp[len] = '\0';
                ctx.args[ctx.argc] = str_dup(temp);
                
                // Also push to object's persistent unified stack as requested
                if (obj->sp < TINYSTACK_STACK_SIZE) {
                    obj->stack[obj->sp].type = VAL_STRING;
                    obj->stack[obj->sp].s = str_dup(temp);
                    obj->sp++;
                }
                
                ctx.argc++;
            }
            char log_data_buf[MAX_INPUT];
            if (ctx.argc > 0) snprintf(log_data_buf, sizeof(log_data_buf), "%.256s | args=%.3800s", obj->name, args_str);
            else strncpy(log_data_buf, obj->name, sizeof(log_data_buf) - 1);
            log_event(p->name, p->current_room->id, "use", log_data_buf);
            interpret_tinystack(p, obj->program, obj, &ctx);
            free_exec_context(&ctx);
        } else send_to_player(p, "Nothing happens.\r\n");
    } else send_to_player(p, "You don't see that here.\r\n");
}

void cmd_help_program(Player *p) {
    send_to_player(p, "\r\nTinyStack Programming Language:\r\n");
    send_to_player(p, "  Arithmetic: add, sub, mul, div, sqrt, pow, abs, seed, rand\r\n");
    send_to_player(p, "  Strings: concat, substring, length, atoi (S->I), itoa (I->S)\r\n");
    send_to_player(p, "  Logic & Reflection: eq, gt, lt, contains, isint, isstr\r\n");
    send_to_player(p, "  Stochastic: random_item (selects from space-separated string)\r\n");
    send_to_player(p, "  Control: if ... else ... end, while ... end, foreach ... end\r\n");
    send_to_player(p, "  Stack: dup, drop, swap, peek, push, print, dropn\r\n");
    send_to_player(p, "  Variables: store <name>, load <name>\r\n");
    send_to_player(p, "  Arguments: arg <n>, argc (use <obj> p1 p2 ...)\r\n");
    send_to_player(p, "  World Sensing: sense_location, sense_description, sense_exits,\r\n");
    send_to_player(p, "                 sense_objects, sense_players, sense_say, sense_say_id,\r\n");
    send_to_player(p, "                 sense_notes, sense_held, sense_user,\r\n");
    send_to_player(p, "                 sense_time (0-23), sense_weather\r\n");
    send_to_player(p, "  Bridge: say, mud_look, mud_go, mud_take, mud_drop, mud_cmd\r\n");
    send_to_player(p, "\r\nExample: load count 1 add store count\r\n");
    send_to_player(p, "Example: sense_user \"none\" neq if \"Zap!\" say end\r\n");
}
void cmd_adddoor(Player *p, const char *arg) {
    if (!arg || !*arg) { send_to_player(p, "Usage: adddoor <direction>\r\n"); return; }
    char dir_str[32];
    strncpy(dir_str, arg, 31);
    dir_str[31] = '\0';
    trim_whitespace(dir_str);
    to_lowercase(dir_str);
    Direction dir = DIR_NONE;
    for (int i = 0; i < MAX_EXITS; i++) {
        if (strcmp(dir_str, direction_names[i]) == 0) { dir = (Direction)i; break; }
    }
    if (dir == DIR_NONE) { send_to_player(p, "Invalid direction.\r\n"); return; }
    if (!p->current_room->exits[dir].to) { send_to_player(p, "There is no exit in that direction.\r\n"); return; }
    if (p->current_room->exits[dir].has_door) { send_to_player(p, "There is already a door in that direction.\r\n"); return; }

    p->current_room->exits[dir].has_door = true;
    p->current_room->exits[dir].is_open = false; // Add door closed by default
    
    // Set the other side too
    int opp = (dir == DIR_NORTH) ? DIR_SOUTH : (dir == DIR_SOUTH) ? DIR_NORTH : (dir == DIR_EAST) ? DIR_WEST : DIR_EAST;
    p->current_room->exits[dir].to->exits[opp].has_door = true;
    p->current_room->exits[dir].to->exits[opp].is_open = false;

    char log_data[64];
    snprintf(log_data, sizeof(log_data), "%s | closed", direction_names[dir]);
    log_event(p->name, p->current_room->id, "door_state", log_data);

    send_to_player(p, "You add a door to the %s.\r\n", direction_names[dir]);
    broadcast_to_room(p, p->current_room, "\r\n%s adds a door to the %s.\r\n", p->name, direction_names[dir]);
}
