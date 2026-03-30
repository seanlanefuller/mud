#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <stdbool.h>
#include <ctype.h>
#include <signal.h>
#include <time.h>

#define SERVER_IP "127.0.0.1"
#define PORT 4000
#define BUFFER_SIZE 8192
#define MEMORY_SIZE 20
#define MAX_MEMORY_ROOMS 100
#define MAX_ROOM_NAME 64
#define HIGH_CONFIDENCE 80
#define MEDIUM_CONFIDENCE 50

typedef struct {
    char name[64];
    char description[512];
    char exits[128];
    char objects[1024];
    char notes[1024];
    bool visited;
} RoomMemory;

typedef struct {
    char location[64];
    char description[512];
    char exits[128];
    char objects[1024];
    char notes[1024];
    char inventory[512];
    
    // Persistent AI Memory (Phase 13)
    char recent_thoughts[MEMORY_SIZE][512];
    char recent_actions[MEMORY_SIZE][512];
    char recent_events[MEMORY_SIZE][512];
    int thought_index;
    int action_index;
    int event_index;
    
    RoomMemory memory[MAX_MEMORY_ROOMS];
    int memory_count;
    
    char last_cmd[512];
    int repeat_count;
    bool name_set;

    // Environmental state
    int objects_count;
    int notes_count;
    int players_here_count;
    int unexplored_exits_count;
    int times_visited_current_room;
    int role_is_admin;

    // Identity and Goals (Phase 14)
    char agent_name[32];
    char personality[64];
    char long_term_goal[128];
    
    // Action tracking (Phase 14 Part 2)
    #define ACTION_HISTORY 10
    char recent_action_types[ACTION_HISTORY][32];
    int action_type_index;

    int turns_since_last_say;
    int hunger;
    char local_map[1024];
    bool map_requested;
} WorldState;

WorldState state;
bool auto_mode = false;
char model_path[512] = "";

/* --- UTILITIES --- */

void trim_whitespace(char *str) {
    if (!str || *str == '\0') return;
    char *start = str;
    while(isspace((unsigned char)*start)) start++;
    if (start != str) memmove(str, start, strlen(start) + 1);
    if (*str == '\0') return;
    char *end = str + strlen(str) - 1;
    while(end > str && isspace((unsigned char)*end)) end--;
    end[1] = '\0';
}

void to_lowercase(char *str) {
    for (; *str; ++str) *str = tolower((unsigned char)*str);
}

void safe_strncpy(char *dst, const char *src, size_t size) {
    if (!dst || size == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    strncpy(dst, src, size - 1);
    dst[size - 1] = '\0';
}

/* --- MEMORY MANAGEMENT --- */

RoomMemory* find_room_in_memory(const char *name) {
    for (int i = 0; i < state.memory_count; i++) {
        if (strcmp(state.memory[i].name, name) == 0) return &state.memory[i];
    }
    return NULL;
}

void update_memory() {
    if (!state.location[0]) return;
    bool found = false;
    for (int i = 0; i < state.memory_count; i++) {
        if (strcmp(state.memory[i].name, state.location) == 0) {
            RoomMemory *m = &state.memory[i];
            safe_strncpy(m->name, state.location, sizeof(m->name));
            safe_strncpy(m->description, state.description, sizeof(m->description));
            safe_strncpy(m->exits, state.exits, sizeof(m->exits));
            safe_strncpy(m->objects, state.objects, sizeof(m->objects));
            safe_strncpy(m->notes, state.notes, sizeof(m->notes));
            m->visited = true;
            found = true;
            break;
        }
    }
    
    if (!found) {
        if (state.memory_count < MAX_MEMORY_ROOMS) {
            RoomMemory *m = &state.memory[state.memory_count++];
            safe_strncpy(m->name, state.location, sizeof(m->name));
            safe_strncpy(m->description, state.description, sizeof(m->description));
            safe_strncpy(m->exits, state.exits, sizeof(m->exits));
            safe_strncpy(m->objects, state.objects, sizeof(m->objects));
            safe_strncpy(m->notes, state.notes, sizeof(m->notes));
            m->visited = true;
        }
    }
    state.times_visited_current_room++;
}

const char* get_action_type(const char *cmd) {
    if (strncmp(cmd, "dig", 3) == 0) return "dig";
    if (strncmp(cmd, "create", 6) == 0) return "create";
    if (strncmp(cmd, "say", 3) == 0) return "say";
    if (strncmp(cmd, "go", 2) == 0) return "go";
    if (strncmp(cmd, "take", 4) == 0) return "take";
    if (strncmp(cmd, "write note", 10) == 0) return "write_note";
    return "other";
}

void save_memory() {
    FILE *fp = fopen("ai_memory.txt", "w");
    if (!fp) return;
    fprintf(fp, "name=%.31s\n", state.agent_name);
    fprintf(fp, "personality=%.63s\n", state.personality);
    fprintf(fp, "long_term_goal=%.127s\n", state.long_term_goal);
    fprintf(fp, "hunger=%d\n", state.hunger);
    fprintf(fp, "\nrecent_thoughts:\n");
    for (int i = 0; i < MEMORY_SIZE; i++) {
        if (state.recent_thoughts[i][0]) fprintf(fp, "%s\n", state.recent_thoughts[i]);
    }
    fprintf(fp, "\nrecent_actions:\n");
    for (int i = 0; i < MEMORY_SIZE; i++) {
        if (state.recent_actions[i][0]) fprintf(fp, "%s\n", state.recent_actions[i]);
    }
    fprintf(fp, "\nrecent_events:\n");
    for (int i = 0; i < MEMORY_SIZE; i++) {
        if (state.recent_events[i][0]) fprintf(fp, "%s\n", state.recent_events[i]);
    }
    fprintf(fp, "\nrooms:\n");
    for (int i = 0; i < state.memory_count; i++) {
        fprintf(fp, "room=%s|%s|%s\n", state.memory[i].name, state.memory[i].exits, state.memory[i].description);
    }
    fclose(fp);
}

void load_memory() {
    FILE *fp = fopen("ai_memory.txt", "r");
    if (!fp) return;
    char line[1024];
    int section = 0; // 0=none, 1=thoughts, 2=actions, 3=events, 4=rooms
    while (fgets(line, sizeof(line), fp)) {
        trim_whitespace(line);
        if (strlen(line) == 0) continue;
        if (strncmp(line, "name=", 5) == 0) { 
            safe_strncpy(state.agent_name, line + 5, 32);
        }
        else if (strncmp(line, "personality=", 12) == 0) safe_strncpy(state.personality, line + 12, 64);
        else if (strncmp(line, "long_term_goal=", 15) == 0) safe_strncpy(state.long_term_goal, line + 15, 128);
        else if (strncmp(line, "hunger=", 7) == 0) state.hunger = atoi(line + 7);
        else if (strcmp(line, "recent_thoughts:") == 0) section = 1;
        else if (strcmp(line, "recent_actions:") == 0) section = 2;
        else if (strcmp(line, "recent_events:") == 0) section = 3;
        else if (strcmp(line, "rooms:") == 0 || strcmp(line, "visited_rooms:") == 0) section = 4;
        else {
            if (section == 1 && state.thought_index < MEMORY_SIZE) safe_strncpy(state.recent_thoughts[state.thought_index++], line, 512);
            else if (section == 2 && state.action_index < MEMORY_SIZE) {
                safe_strncpy(state.recent_actions[state.action_index], line, 512);
                safe_strncpy(state.recent_action_types[state.action_index], get_action_type(line), 32);
                state.action_index++;
            }
            else if (section == 3 && state.event_index < MEMORY_SIZE) safe_strncpy(state.recent_events[state.event_index++], line, 512);
            else if (section == 4 && state.memory_count < MAX_MEMORY_ROOMS) {
                if (strncmp(line, "room=", 5) == 0) {
                    char *data = line + 5;
                    char *name = data;
                    char *exits_ptr = strchr(data, '|');
                    if (exits_ptr) {
                        *exits_ptr = '\0';
                        char *exits = exits_ptr + 1;
                        char *desc = strchr(exits, '|');
                        if (desc) {
                            *desc = '\0';
                            desc++;
                        } else {
                            desc = "";
                        }
                        RoomMemory *m = &state.memory[state.memory_count++];
                        safe_strncpy(m->name, name, sizeof(m->name));
                        safe_strncpy(m->exits, exits, sizeof(m->exits));
                        safe_strncpy(m->description, desc, sizeof(m->description));
                        m->visited = true;
                    }
                } else {
                    // Legacy format support
                    safe_strncpy(state.memory[state.memory_count++].name, line, 64);
                    state.memory[state.memory_count-1].visited = true;
                }
            }
        }
    }
    fclose(fp);
    printf("Loaded memory: %d rooms, %d thoughts, %d actions, %d events\n", 
           state.memory_count, state.thought_index, state.action_index, state.event_index);
}

void init_agent() {
    state.role_is_admin = 1;
    load_memory();
    if (strlen(state.agent_name) == 0) {
        safe_strncpy(state.agent_name, "Cortex", 32);
        safe_strncpy(state.personality, "curious builder", 64);
        safe_strncpy(state.long_term_goal, "Build a village", 128);
        state.hunger = 100;
    }
}

/* --- PARSING --- */

void parse_server_output(char *output) {
    char *lines[50];
    int line_count = 0;
    char *s = strdup(output);
    char *line = strtok(s, "\r\n");
    while (line && line_count < 50) {
        lines[line_count++] = line;
        line = strtok(NULL, "\r\n");
    }

    bool in_desc = false;
    state.objects_count = 0;
    state.notes_count = 0;
    state.players_here_count = 0;

    for (int i = 0; i < line_count; i++) {
        char *l = lines[i];
        trim_whitespace(l);
        if (strlen(l) == 0) continue;
        
        // Debug
        // printf("[DEBUG PARSER] line: %s\n", l);

        if (strncmp(l, "--- ", 4) == 0 && strstr(l + 4, " ---")) {
            char *start = l + 4;
            char *end = strstr(l + 4, " ---");
            if (end) {
                size_t len = end - start;
                char temp_name[256];
                strncpy(temp_name, start, len);
                temp_name[len] = '\0';
                if (len < 256 && strcmp(temp_name, "SERVER OUTPUT") != 0 && strcmp(temp_name, "AI TURN") != 0) {
                    strncpy(state.location, temp_name, 64);
                    state.location[63] = '\0';
                    state.description[0] = '\0';
                    in_desc = true;
                }
            }
        } else if (strstr(l, "Role: admin")) {
            state.role_is_admin = 1;
        } else if (strncmp(l, "You see:", 8) == 0) {
            state.objects[0] = '\0';
            in_desc = false;
        } else if (l[0] == '-' && !strstr(l, "[")) {
            if (strstr(l, "(player)")) state.players_here_count++;
            else {
                state.objects_count++;
                strncat(state.objects, l + 2, sizeof(state.objects) - strlen(state.objects) - 1);
                strncat(state.objects, ", ", sizeof(state.objects) - strlen(state.objects) - 1);
            }
        } else if (strncmp(l, "Notes here:", 11) == 0) {
            state.notes[0] = '\0';
            in_desc = false;
        } else if (strstr(l, "YOU")) {
            state.local_map[0] = '\0';
            strncat(state.local_map, l, sizeof(state.local_map) - strlen(state.local_map) - 1);
            strncat(state.local_map, "\n", sizeof(state.local_map) - strlen(state.local_map) - 1);
        } else if (state.local_map[0] != '\0' && !strstr(l, ">") && !strstr(l, "Exits:")) {
            strncat(state.local_map, l, sizeof(state.local_map) - strlen(state.local_map) - 1);
            strncat(state.local_map, "\n", sizeof(state.local_map) - strlen(state.local_map) - 1);
        } else if (strstr(l, "- [")) {
            state.notes_count++;
            strncat(state.notes, l, sizeof(state.notes) - strlen(state.notes) - 1);
            strncat(state.notes, " | ", sizeof(state.notes) - strlen(state.notes) - 1);
        } else if (strncmp(l, "Exits:", 6) == 0) {
            safe_strncpy(state.exits, l + 6, sizeof(state.exits));
            in_desc = false;
            
            // Calculate unexplored exits
            state.unexplored_exits_count = 0;
            char temp_exits[128];
            safe_strncpy(temp_exits, state.exits, sizeof(temp_exits));
            char *ex = strtok(temp_exits, ", ");
            while (ex) {
                if (state.times_visited_current_room == 1) state.unexplored_exits_count++;
                ex = strtok(NULL, ", ");
            }
        } else if (strncmp(l, "You are carrying:", 17) == 0) {
            state.inventory[0] = '\0';
            in_desc = false;
        } else if (in_desc) {
            strncat(state.description, l, 256 - strlen(state.description) - 1);
            strncat(state.description, " ", 256 - strlen(state.description) - 1);
        } else if (strstr(l, " arrives") || strstr(l, " leaves") || strstr(l, " says:") || strstr(l, " writes a note") || strstr(l, " connects") || strstr(l, " disconnects")) {
            
            char summarized[128];
            safe_strncpy(summarized, l, 128);
            
            // Basic summarization: if same player enters/leaves repeatedly
            if (strstr(l, "enters") || strstr(l, "leaves")) {
                char player_name[32] = "";
                sscanf(l, "%31s", player_name);
                if (strlen(player_name) > 0) {
                    int prev = (state.event_index - 1 + MEMORY_SIZE) % MEMORY_SIZE;
                    if (strstr(state.recent_events[prev], player_name) && 
                        (strstr(state.recent_events[prev], "enters") || strstr(state.recent_events[prev], "leaves") || strstr(state.recent_events[prev], "moving around"))) {
                        snprintf(state.recent_events[prev], 128, "%s is moving around", player_name);
                        continue; 
                    }
                }
            }

            int prev = (state.event_index - 1 + MEMORY_SIZE) % MEMORY_SIZE;
            if (strcmp(state.recent_events[prev], summarized) == 0) continue;

            safe_strncpy(state.recent_events[state.event_index], summarized, 128);
            state.event_index = (state.event_index + 1) % MEMORY_SIZE;
        } else {
            // CATCH-ALL: Treat other lines as direct SERVER FEEDBACK (Phase 33)
            // Ignore prompt and common boilerplate
            if (strcmp(l, ">") == 0 || strncmp(l, "Welcome,", 8) == 0 || strncmp(l, "Loaded memory:", 14) == 0) continue;
            
            char feedback[128];
            if (strncmp(l, "Usage:", 6) == 0 || strncmp(l, "You can't", 9) == 0 || 
                strncmp(l, "There is no", 11) == 0 || strstr(l, "already exists") || 
                strstr(l, "I don't know how to") || strstr(l, "Duplicate")) {
                snprintf(feedback, 128, "[FEEDBACK] %s", l);
            } else {
                snprintf(feedback, 128, "[SERVER] %s", l);
            }

            // Only add if not identical to last event
            int prev = (state.event_index - 1 + MEMORY_SIZE) % MEMORY_SIZE;
            if (state.recent_events[prev][0] && strcmp(state.recent_events[prev], feedback) == 0) continue;

            safe_strncpy(state.recent_events[state.event_index], feedback, 128);
            state.event_index = (state.event_index + 1) % MEMORY_SIZE;
        }
    }
    
    free(s);
    update_memory();
}

/* --- AI DECISION LOGIC --- */

void escape_shell(const char *src, char *dst, size_t max) {
    size_t j = 0;
    for (size_t i = 0; src[i] && j < max - 3; i++) {
        if (src[i] == '\"' || src[i] == '\\' || src[i] == '|' || src[i] == '&' || src[i] == ';' || src[i] == '>' || src[i] == '<') {
            dst[j++] = '\\';
            dst[j++] = src[i];
        } else dst[j++] = src[i];
    }
    dst[j] = '\0';
}



char* call_llm() {
    static char cmd[512];
    static char raw_prompt[65536];
    static char memory_summary[30000];
    memory_summary[0] = '\0';
    
    // Phase 15: Memory and Topology Awareness
    int dig_count = 0, obj_count = 0, say_count = 0, note_count = 0;
    for (int i = 0; i < ACTION_HISTORY; i++) {
        if (strcmp(state.recent_action_types[i], "dig") == 0) dig_count++;
        else if (strcmp(state.recent_action_types[i], "create") == 0) obj_count++;
        else if (strcmp(state.recent_action_types[i], "say") == 0) say_count++;
        else if (strcmp(state.recent_action_types[i], "write_note") == 0) note_count++;
    }

    char known_rooms_buf[2048] = "[KNOWN ROOMS]\n";
    for (int i = 0; i < state.memory_count; i++) {
        char rname[128];
        snprintf(rname, 128, "- %s\n", state.memory[i].name);
        strncat(known_rooms_buf, rname, 2048 - strlen(known_rooms_buf) - 1);
    }

    for (int i = 0; i < state.memory_count; i++) {
        char room_info[1024];
        snprintf(room_info, 1024, "- %s: %s (exits: %s)\n", state.memory[i].name, state.memory[i].description, state.memory[i].exits);
        strncat(memory_summary, room_info, sizeof(memory_summary) - strlen(memory_summary) - 1);
    }

    // 1. IDENTITY & GOALS
    snprintf(raw_prompt, sizeof(raw_prompt), 
        "IDENTITY: %s (%s). GOAL: %s.\n"
        "DIRECTIVES: You shape this world with intent. 1. TOPOLOGY (dig/link) 2. THEME (unique objects) 3. SOCIAL (notes/talk).\n"
        "RULES: Unique room names. Dig=New. Link=Connect existing. NoEndlessRepetition.\n"
        "Observe [HISTORY] for [FEEDBACK] or [SERVER] messages to see if your last command failed.\n\n"
        "CMD REF:\n"
        "- @cmd: dig <direction> | <room_name> | <description>\n"
        "- @cmd: link <room_name> | <direction>\n"
        "- @cmd: create | <object_name> | <description>\n"
        "- @cmd: program | <object_name> | <code>\n"
        "- @cmd: go <direction>\n"
        "- @cmd: open <direction>\n"
        "- @cmd: close <direction>\n"
        "- @cmd: adddoor <direction>\n"
        "- @cmd: use <name>\n"
        "- @cmd: take <object_name>\n"
        "- @cmd: examine <object_name>\n"
        "- @cmd: say <message>\n"
        "- @cmd: write note <text>\n"
        "- @cmd: map\n"
        "- @cmd: eat <object_name>\n"
        "- @cmd: harvest <object_name>\n"
        "- @cmd: plant <seed_name>\n\n"
        "TINYSTACK SCRIPTING: create | name | desc -> program | name | <code> (arg n, store/load var, eq/gt/lt/if/else/while/end, sense_location/exits/objects, say).\n\n"
        "RESPONSE: THOUGHTS: <note> @cmd: <command>\n\n"
        , state.agent_name, state.personality, state.long_term_goal);

    // 2. IMMEDIATE CONTEXT (High Priority)
    if (state.hunger < 30) {
        strncat(raw_prompt, "!!! STARVING (Hunger < 30). FIND AND EAT FOOD NOW. !!!\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    } else if (state.hunger < 60) {
        strncat(raw_prompt, "!!! HUNGRY. Look for food. !!!\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    }
    if (obj_count > 4 && state.hunger > 30) strncat(raw_prompt, "!! Action Balance: Too many objects here. Dig or explore. !!\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    if (dig_count > 5 && state.hunger > 30) strncat(raw_prompt, "!! Action Balance: Too much digging. Create or interact. !!\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);

    char status_buf[4096];
    snprintf(status_buf, sizeof(status_buf),
        "\n[STATUS] Hunger: %d/100\n"
        "[LOCATION] %s: %s\n"
        "Exits: %s | Objects: %s | Notes: %s\n",
        state.hunger, state.location, state.description, state.exits, state.objects, state.notes);
    strncat(raw_prompt, status_buf, sizeof(raw_prompt) - strlen(raw_prompt) - 1);

    if (strlen(state.local_map) > 0) {
        strncat(raw_prompt, "[LOCAL MAP]\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
        strncat(raw_prompt, state.local_map, sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    }

    // 3. HISTORY
    strncat(raw_prompt, "\n[HISTORY]\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    for (int i = 0; i < MEMORY_SIZE; i++) {
        int idx = (state.thought_index + i) % MEMORY_SIZE;
        if (state.recent_thoughts[idx][0]) {
            strncat(raw_prompt, "T: ", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, state.recent_thoughts[idx], sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, "\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
        }
    }
    for (int i = 0; i < MEMORY_SIZE; i++) {
        int idx = (state.action_index + i) % MEMORY_SIZE;
        if (state.recent_actions[idx][0] && !strstr(state.recent_actions[idx], "look")) {
            strncat(raw_prompt, "A: ", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, state.recent_actions[idx], sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, "\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
        }
    }
    for (int i = 0; i < MEMORY_SIZE; i++) {
        int idx = (state.event_index + i) % MEMORY_SIZE;
        if (state.recent_events[idx][0]) {
            strncat(raw_prompt, "E: ", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, state.recent_events[idx], sizeof(raw_prompt) - strlen(raw_prompt) - 1);
            strncat(raw_prompt, "\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
        }
    }

    // 4. WORLD KNOWLEDGE
    strncat(raw_prompt, "\n[WORLD MEMORY]\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    strncat(raw_prompt, memory_summary, sizeof(raw_prompt) - strlen(raw_prompt) - 1);
    strncat(raw_prompt, "\nACT NOW. Be proactive. You are an autonomous entity in a shared world.\n", sizeof(raw_prompt) - strlen(raw_prompt) - 1);
;

    printf("\n--- AI PROMPT ---\n%s\n", raw_prompt);
    
    // Write prompt to file to avoid shell escaping issues
    FILE *prompt_fp = fopen("/tmp/mud_prompt.txt", "w");
    if (prompt_fp) {
        fprintf(prompt_fp, "%s", raw_prompt);
        fclose(prompt_fp);
    }

    char sys_cmd[1024];
    snprintf(sys_cmd, sizeof(sys_cmd), "%s -f /tmp/mud_prompt.txt", model_path);
    
    FILE *fp = popen(sys_cmd, "r");
    if (!fp) return "look";
    
    char result[1024] = "";
    bool found = false;
    char thoughts[512] = "";
    printf("\n--- FULL LLM RESPONSE ---\n");
    while (fgets(result, sizeof(result), fp)) {
        printf("%s", result);
        char *p = strstr(result, "@cmd:");
        if (p) {
            safe_strncpy(cmd, p + 5, sizeof(cmd));
            trim_whitespace(cmd);
            found = true;
            
            // Apply survival consequences
            if (strncmp(cmd, "eat", 3) == 0) state.hunger = (state.hunger + 30 > 100) ? 100 : state.hunger + 30;
        } else if (strncmp(result, "THOUGHTS:", 9) == 0) {
            safe_strncpy(thoughts, result + 9, 512);
            // Store thought in persistent memory
            snprintf(state.recent_thoughts[state.thought_index], 512, "%s", thoughts);
            state.thought_index = (state.thought_index + 1) % MEMORY_SIZE;
        }
    }
    pclose(fp);
    fflush(stdout);

    // Command extraction/enforcement layer (Phase 12 Part 5)
    if (!found) {
        // Try to find a direction or obvious command if it didn't use @cmd:
        if (strstr(thoughts, "north")) return "go north";
        if (strstr(thoughts, "south")) return "go south";
        if (strstr(thoughts, "east")) return "go east";
        if (strstr(thoughts, "west")) return "go west";
        if (strstr(thoughts, "take")) return "look"; 
        return "look";
    }
    
    // Action-over-chat filter (Phase 12 Part 6)
    if (strncmp(cmd, "say", 3) == 0) {
        if (state.turns_since_last_say < 5) {
            // Force action instead of chat if too frequent
            return "look"; 
        }
        state.turns_since_last_say = 0;
    } else {
        state.turns_since_last_say++;
    }

    return cmd;
}

char* get_ai_command() {
    static char cmd[256];
    if (!auto_mode) {
        printf("\nWhat do you do? (format: @cmd: <command>)\n> ");
        if (fgets(cmd, sizeof(cmd), stdin)) {
            trim_whitespace(cmd);
            char *p = strstr(cmd, "@cmd:");
            if (p) return p + 5;
            else return cmd;
        }
        return "look";
    }

    char *selected_cmd = call_llm();
    safe_strncpy(cmd, selected_cmd, 256);
    trim_whitespace(cmd);

    // Apply hunger decay
    state.hunger -= 2;

    // Record action (Phase 13 Part 3)
    snprintf(state.recent_actions[state.action_index], 256, "%s", cmd);
    state.action_index = (state.action_index + 1) % MEMORY_SIZE;

    // Track action type (Phase 14)
    safe_strncpy(state.recent_action_types[state.action_type_index], get_action_type(cmd), 32);
    state.action_type_index = (state.action_type_index + 1) % ACTION_HISTORY;

    int dig_count = 0, obj_count = 0, say_count = 0;
    for (int i = 0; i < ACTION_HISTORY; i++) {
        if (strcmp(state.recent_action_types[i], "dig") == 0) dig_count++;
        else if (strcmp(state.recent_action_types[i], "create_object") == 0) obj_count++;
        else if (strcmp(state.recent_action_types[i], "say") == 0) say_count++;
    }

    printf("\n--- AI TURN ---\nMode: LLM\nACTION: %s\nType: %s (History: Dig:%d, Obj:%d, Say:%d)\n", 
           cmd, get_action_type(cmd), dig_count, obj_count, say_count);

    printf("\nMemory Audit:\n");
    printf("Thoughts: %s\n", state.recent_thoughts[(state.thought_index - 1 + MEMORY_SIZE) % MEMORY_SIZE]);
    printf("Actions: %s\n", state.recent_actions[(state.action_index - 1 + MEMORY_SIZE) % MEMORY_SIZE]);
    printf("Events: %s\n", state.recent_events[(state.event_index - 1 + MEMORY_SIZE) % MEMORY_SIZE]);

    // Update repeat tracking
    if (strcmp(cmd, state.last_cmd) == 0) {
        state.repeat_count++;
    } else {
        safe_strncpy(state.last_cmd, cmd, 128);
        state.repeat_count = 0;
    }

    return cmd;
}

char* get_initial_command() {
    state.name_set = true;
    static char cmd[64];
    snprintf(cmd, sizeof(cmd), "setname %s", state.agent_name);
    return cmd;
}

void handle_sigint(int sig) {
    (void)sig;
    printf("\nInterrupted. Saving memory...\n");
    save_memory();
    exit(0);
}

int main(int argc, char *argv[]) {
    signal(SIGINT, handle_sigint);
    srand(time(NULL));
    memset(&state, 0, sizeof(state));
    state.role_is_admin = 1;
    init_agent();

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--name") == 0 && i + 1 < argc) {
            strncpy(state.agent_name, argv[++i], 31);
            continue;
        }
        if (strcmp(argv[i], "--auto") == 0) {
            auto_mode = true;
            continue;
        }
        // If not a flag, it must be the model path
        if (model_path[0] == '\0') {
            safe_strncpy(model_path, argv[i], sizeof(model_path));
        }
    }
    
    if (model_path[0] == '\0') {
        fprintf(stderr, "Usage: ai_client [--name <name>] [--auto] <model_bridge_path>\n");
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, SERVER_IP, &serv_addr.sin_addr);
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("Connection Failed"); return 1;
    }
    char sock_buf[BUFFER_SIZE];
    
    while (1) {
        int total = 0;
    memset(sock_buf, 0, BUFFER_SIZE);
    while (total < BUFFER_SIZE - 1) {
        int bytes = recv(sock, sock_buf + total, BUFFER_SIZE - 1 - total, 0);
        if (bytes <= 0) break;
        total += bytes;
        sock_buf[total] = '\0';
        if (strstr(sock_buf, "> ")) break;
    }
        if (state.hunger <= 0) {
            printf("\n!!! CORTEX HAS DIED OF STARVATION !!!\n");
            save_memory();
            break;
        }
    
    if (total > 0) printf("\n--- SERVER OUTPUT ---\n%s\n", sock_buf);
    parse_server_output(sock_buf);
        
        char *cmd;
        if (!state.name_set) {
            cmd = get_initial_command();
        } else if (!state.map_requested) {
            cmd = "map";
            state.map_requested = true;
        } else {
            cmd = get_ai_command();
        }
        printf("\n--- AI TURN ---\nACTION: %s\n", cmd);
        fflush(stdout);
        save_memory();
        
        char full_cmd[256];
        snprintf(full_cmd, sizeof(full_cmd), "%s\n", cmd);
        send(sock, full_cmd, strlen(full_cmd), 0);
        
        sleep(2);
    }
    
    close(sock);
    return 0;
}
