#ifndef COMMANDS_H
#define COMMANDS_H

#include "common.h"

void handle_command(Player *p, char *line);

// Command handlers (moved from main.c)
void cmd_look(Player *p);
void cmd_help(Player *p);
void cmd_go(Player *p, const char *arg);
void cmd_take(Player *p, const char *arg);
void cmd_drop(Player *p, const char *arg);
void cmd_inventory(Player *p);
void cmd_say(Player *p, const char *arg);
void cmd_who(Player *p);
void cmd_write_note(Player *p, const char *text);
void cmd_read_note(Player *p, int id);
void cmd_erase_note(Player *p, int id);
void cmd_setname(Player *p, const char *name);
void cmd_whoami(Player *p);
void cmd_dig(Player *p, const char *arg);
void cmd_create(Player *p, const char *arg);
void cmd_program(Player *p, const char *arg);
void cmd_delete(Player *p, const char *arg);
void cmd_extract(Player *p, const char *arg);
void cmd_eat(Player *p, const char *arg);
void cmd_harvest(Player *p, const char *arg);
void cmd_plant(Player *p, const char *arg);
void cmd_examine(Player *p, const char *arg);
void cmd_link(Player *p, const char *arg);
void cmd_map(Player *p, const char *arg);
void cmd_use(Player *p, const char *arg);
void cmd_open(Player *p, const char *arg);
void cmd_close(Player *p, const char *arg);
void cmd_adddoor(Player *p, const char *arg);
void cmd_help_program(Player *p);

#endif
