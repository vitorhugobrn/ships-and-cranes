#include "port_sim.h"

char event_log[MAX_EVENT_LINES][256];
int  event_head  = 0;
int  event_count = 0;
pthread_mutex_t event_mutex = PTHREAD_MUTEX_INITIALIZER;

void log_event(const char *color, const char *tag, const char *fmt, ...) {
    char msg[180];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    char line[256];
    snprintf(line, sizeof(line), CLR_GRAY "[%6.1fs]" RST " %s%-14s" RST " %s", sim_elapsed(), color, tag, msg);

    pthread_mutex_lock(&event_mutex);
    snprintf(event_log[event_head], sizeof(event_log[0]), "%s", line);
    event_head = (event_head + 1) % MAX_EVENT_LINES;
    if (event_count < MAX_EVENT_LINES)
        event_count++;
    pthread_mutex_unlock(&event_mutex);
}