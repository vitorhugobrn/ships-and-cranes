#include "port_sim.h"

struct timespec sim_start_time;

double sim_elapsed(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (now.tv_sec  - sim_start_time.tv_sec)
         + (now.tv_nsec - sim_start_time.tv_nsec) / 1e9;
}

double fragility_multiplier(Fragility fragility) {
    switch (fragility) {
        case FRAGILE_HIGH: return 2.5;
        case FRAGILE_MED:  return 1.5;
        case FRAGILE_LOW:
        default:           return 1.0;
    }
}

const char *fragility_name(Fragility fragility) {
    switch (fragility) {
        case PRIO_RED:    return "VERMELHA";
        case PRIO_YELLOW: return "AMARELA";
        case PRIO_GREEN:
        default:          return "VERDE";
    }
}

const char *prio_name(CargoPriority priority) {
    switch (priority) {
        case PRIO_RED:    return "VERMELHA";
        case PRIO_YELLOW: return "AMARELA";
        case PRIO_GREEN:
        default:          return "VERDE";
    }
}

const char *prio_color(CargoPriority priority) {
    switch (priority) {
        case PRIO_RED:    return CLR_RED;
        case PRIO_YELLOW: return CLR_YELLOW;
        case PRIO_GREEN:
        default:          return CLR_GREEN;
    }
}

const char *dest_name(Destination destination) {
    return destination == DEST_YARD ? "PATIO" : "CAMINHAO";
}