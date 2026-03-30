#ifndef COMMON_H
#define COMMON_H

#include <stdbool.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

#define MAX_INPUT 4096
#define MAX_ARGS 10
#define MAX_PLAYERS 16
#define MAX_NOTES 1024
#define MAX_NOTES_PER_ROOM 20

typedef enum {
    ROLE_PLAYER = 0,
    ROLE_BUILDER,
    ROLE_ADMIN
} PlayerRole;

extern const char* role_names[];

typedef struct Room Room; // Forward declaration

typedef struct Player_struct {
    int fd;
    char *name;         // dynamically allocated
    bool name_set;
    PlayerRole role;
    Room *current_room;
    char input_buffer[MAX_INPUT];
    int buffer_pos;
    char *output_capture; // NULL if not capturing, else dynamic buffer
    void (*mud_cmd_executor)(struct Player_struct *p, char *line);
} Player;

typedef struct Note {
    int id;
    char *text;         // dynamically allocated
    char *author;       // dynamically allocated
    Room *room;
} Note;

typedef struct KnownPlayer {
    char *name;         // dynamically allocated
    Room *last_room;
} KnownPlayer;

void init_player(Player *p);
void free_player(Player *p);
void init_note(Note *n);
void free_note(Note *n);
void init_known_player(KnownPlayer *kp);
void free_known_player(KnownPlayer *kp);

void send_to_player(Player *p, const char *fmt, ...);
void broadcast_to_room(Player *exclude, Room *room, const char *fmt, ...);

#endif
