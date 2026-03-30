#ifndef LOG_H
#define LOG_H

#include <stdbool.h>

extern bool is_replaying;

void log_event(const char *actor, const char *place, const char *action, const char *data);
void replay_log();

#endif
