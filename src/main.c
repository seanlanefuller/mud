#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <errno.h>
#include <stdarg.h>
#include <time.h>
#include <signal.h>

#include "common.h"
#include "world.h"
#include "object.h"
#include "tinystack.h"
#include "commands.h"
#include "parser.h"
#include "log.h"

/* --- CONFIGURATION & LIMITS --- */
#define PORT 4000
#define MAX_OFFLINE_PLAYERS 100
#define MAX_NOTES 1024
#define MAX_NOTES_PER_ROOM 20

const char* role_names[] = { "player", "builder", "admin" };
bool verbose_mode = false;
bool mud_commands_enabled = true;

/* --- GLOBAL STATE (MANAGED HERE) --- */
Player players[MAX_PLAYERS];
int total_connections = 0;
KnownPlayer known_players[MAX_OFFLINE_PLAYERS];
int known_player_count = 0;
Note notes[MAX_NOTES];
int note_count = 0;
int next_note_id = 1;
bool running = true;

void handle_signal(int sig) {
    (void)sig;
    running = false;
}

/* --- PLAYER MANAGEMENT --- */

void init_player(Player *p) {
    if (!p) return;
    p->fd = -1;
    p->name = NULL;
    p->role = ROLE_PLAYER;
    p->current_room = NULL;
    p->name_set = false;
    p->buffer_pos = 0;
    p->output_capture = NULL;
    p->mud_cmd_executor = handle_command;
}

void free_player(Player *p) {
    if (!p) return;
    str_free(p->name);
    p->name = NULL;
    if (p->output_capture) {
        free(p->output_capture);
        p->output_capture = NULL;
    }
}

void init_known_player(KnownPlayer *kp) {
    if (!kp) return;
    kp->name = NULL;
    kp->last_room = NULL;
}

void free_known_player(KnownPlayer *kp) {
    if (!kp) return;
    str_free(kp->name);
    kp->name = NULL;
}

void init_players() {
    for (int i = 0; i < MAX_PLAYERS; i++) init_player(&players[i]);
}

void update_known_player(const char *name, Room *room) {
    for (int i = 0; i < known_player_count; i++) {
        if (known_players[i].name && strcmp(known_players[i].name, name) == 0) {
            known_players[i].last_room = room;
            return;
        }
    }
    if (known_player_count < MAX_OFFLINE_PLAYERS) {
        init_known_player(&known_players[known_player_count]);
        known_players[known_player_count].name = str_dup(name);
        known_players[known_player_count].last_room = room;
        known_player_count++;
    }
}

Room* get_known_player_room(const char *name) {
    for (int i = 0; i < known_player_count; i++) {
        if (known_players[i].name && strcmp(known_players[i].name, name) == 0) {
            return known_players[i].last_room;
        }
    }
    return NULL;
}

/* --- NOTE SYSTEM --- */

int count_notes_in_room(Room *r) {
    int count = 0;
    for (int i = 0; i < note_count; i++) {
        if (notes[i].room == r) count++;
    }
    return count;
}

void init_note(Note *n) {
    if (!n) return;
    n->id = 0;
    n->text = NULL;
    n->author = NULL;
    n->room = NULL;
}

void free_note(Note *n) {
    if (!n) return;
    str_free(n->text);
    str_free(n->author);
    n->text = n->author = NULL;
}

void add_note(int id, const char *text, const char *author, Room *room) {
    if (note_count >= MAX_NOTES) return;
    Note *n = &notes[note_count++];
    init_note(n);
    n->id = id;
    n->text = str_dup(text);
    n->author = str_dup(author);
    n->room = room;
    if (id >= next_note_id) next_note_id = id + 1;
}

void remove_note(int id) {
    for (int i = 0; i < note_count; i++) {
        if (notes[i].id == id) {
            free_note(&notes[i]);
            memmove(&notes[i], &notes[i+1], (note_count - i - 1) * sizeof(Note));
            note_count--;
            return;
        }
    }
}

/* --- NETWORKING HELPERS --- */

void send_to_player(Player *p, const char *fmt, ...) {
    if (p->fd < 0 && !p->output_capture) return;
    char buf[MAX_INPUT + 512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    
    if (p->output_capture) {
        size_t old_len = strlen(p->output_capture);
        size_t add_len = strlen(buf);
        char *new_buf = realloc(p->output_capture, old_len + add_len + 1);
        if (new_buf) {
            p->output_capture = new_buf;
            memcpy(p->output_capture + old_len, buf, add_len + 1);
        }
    }
    
    if (p->fd >= 0) {
        send(p->fd, buf, strlen(buf), 0);
        if (verbose_mode) {
            printf("[OUT to %s]: %s", p->name, buf);
            fflush(stdout);
        }
    }
}

void broadcast_to_room(Player *exclude, Room *room, const char *fmt, ...) {
    char buf[MAX_INPUT + 512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (verbose_mode) {
        printf("[BROADCAST in %s]: %s", room->id, buf);
        fflush(stdout);
    }
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (players[i].fd >= 0 && players[i].current_room == room && &players[i] != exclude) {
            send(players[i].fd, buf, strlen(buf), 0);
        }
    }
}

/* --- MAIN ENTRY POINT --- */

int main(int argc, char *argv[]) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // Explicitly ensure SA_RESTART is NOT set
    
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0) {
            verbose_mode = true;
        }
    }
    
    init_world();
    init_objects();
    replay_log();
    init_players();
    
    int master_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (master_socket < 0) { perror("socket failed"); exit(EXIT_FAILURE); }
    int opt = 1;
    setsockopt(master_socket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    
    if (bind(master_socket, (struct sockaddr *)&address, sizeof(address)) < 0) { perror("bind failed"); exit(EXIT_FAILURE); }
    if (listen(master_socket, 3) < 0) { perror("listen failed"); exit(EXIT_FAILURE); }
    
    printf("Modular World Server listening on port %d...\n", PORT);
    time_t last_tick = time(NULL);
    while (running) {
        fd_set readfds; FD_ZERO(&readfds); FD_SET(master_socket, &readfds);
        int max_sd = master_socket;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (players[i].fd > 0) {
                FD_SET(players[i].fd, &readfds);
                if (players[i].fd > max_sd) max_sd = players[i].fd;
            }
        }
        
        struct timeval tv;
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        
        int activity = select(max_sd + 1, &readfds, NULL, NULL, &tv);
        
        time_t now = time(NULL);
        if (now > last_tick) {
            update_world();
            last_tick = now;
        }

        if (activity < 0 && errno != EINTR) {
            perror("select error");
            continue;
        }
        if (activity == 0) continue; // Timeout, already handled tick
        if (FD_ISSET(master_socket, &readfds)) {
            int new_socket = accept(master_socket, NULL, NULL);
            bool joined = false;
            for (int i = 0; i < MAX_PLAYERS; i++) {
                if (players[i].fd == -1) {
                    init_player(&players[i]);
                    players[i].fd = new_socket;
                    char idbuf[32];
                    snprintf(idbuf, sizeof(idbuf), "player%d", ++total_connections);
                    players[i].name = str_dup(idbuf);
                    players[i].role = ROLE_ADMIN;
                    Room *restored = get_known_player_room(players[i].name);
                    players[i].current_room = restored ? restored : &world[0];
                    log_event(players[i].name, players[i].current_room->id, "connect", "");
                    send_to_player(&players[i], "Welcome, %s! (Role: %s)\r\n", players[i].name, role_names[players[i].role]);
                    cmd_look(&players[i]);
                    send_to_player(&players[i], "> ");
                    broadcast_to_room(&players[i], players[i].current_room, "\r\n%s has connected.\r\n", players[i].name);
                    joined = true; break;
                }
            }
            if (!joined) { send(new_socket, "Server full.\r\n", 14, 0); close(new_socket); }
        }
        for (int i = 0; i < MAX_PLAYERS; i++) {
            int sd = players[i].fd;
            if (sd > 0 && FD_ISSET(sd, &readfds)) {
                char buf[MAX_INPUT]; int valread = read(sd, buf, sizeof(buf));
                if (valread == 0) {
                    log_event(players[i].name, players[i].current_room->id, "disconnect", "lost connection");
                    broadcast_to_room(&players[i], players[i].current_room, "\r\n%s has disconnected.\r\n", players[i].name);
                    close(sd);
                    free_player(&players[i]);
                    players[i].fd = -1;
                } else {
                    for (int j = 0; j < valread; j++) {
                        char c = buf[j];
                        if (c == '\n' || c == '\r') {
                            if (players[i].buffer_pos > 0) {
                                players[i].input_buffer[players[i].buffer_pos] = '\0';
                                handle_command(&players[i], players[i].input_buffer);
                                players[i].buffer_pos = 0;
                            }
                        } else if (players[i].buffer_pos < MAX_INPUT - 1) players[i].input_buffer[players[i].buffer_pos++] = c;
                    }
                }
            }
        }
    }
    
    printf("Cleaning up memory...\n");
    for (int i = 0; i < MAX_PLAYERS; i++) if (players[i].fd >= 0) free_player(&players[i]);
    for (int i = 0; i < room_count; i++) free_room(&world[i]);
    for (int i = 0; i < object_count; i++) free_object(&objects[i]);
    for (int i = 0; i < note_count; i++) free_note(&notes[i]);
    for (int i = 0; i < known_player_count; i++) free_known_player(&known_players[i]);
    
    close(master_socket);
    return 0;
}
