#pragma once

#define _DEFAULT_SOURCE
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdatomic.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <semaphore.h>
#include <unistd.h>
#include <errno.h>

#define MAX_SHIPS        128
#define MAX_CONTAINERS   512
#define MAX_CRANES       8
#define MAX_DOCKS        4
#define MAX_TRUCKS       16
#define MAX_YARD_WORKERS 2
#define T_BASE_SIM       90.0
#define TIME_SCALE       0.01
#define MAX_EVENT_LINES  8

#define RST         "\033[0m"
#define BOLD        "\033[1m"
#define CLR_RED     "\033[31m"
#define CLR_GREEN   "\033[32m"
#define CLR_YELLOW  "\033[33m"
#define CLR_BLUE    "\033[34m"
#define CLR_MAGENTA "\033[35m"
#define CLR_CYAN    "\033[36m"
#define CLR_GRAY    "\033[90m"

typedef enum { FRAGILE_LOW, FRAGILE_MED, FRAGILE_HIGH } Fragility;
typedef enum { PRIO_GREEN, PRIO_YELLOW, PRIO_RED } CargoPriority;
typedef enum { DEST_YARD, DEST_TRUCK } Destination;
typedef enum { CONTAINER_WAITING, CONTAINER_UNLOADING, CONTAINER_FINISHED } ContainerState;

typedef struct {
    uint32_t       id;
    Fragility      fragility;
    CargoPriority  priority;
    Destination    destination;
    uint32_t       ship_id;
    double         unload_time;
    ContainerState state;
} Container;

typedef struct {
    int32_t        id;
    CargoPriority  priority;
    Container     *containers;
    uint32_t       num_containers;
    uint32_t       arrival_delay;
    double         arrival_time;
    pthread_mutex_t lock;
    pthread_cond_t  unloaded;
    int             containers_remaining;
    bool            is_docked;
} Ship;

typedef struct Dock Dock;

typedef struct {
    int32_t      id;
    pthread_t    thread;
    _Atomic bool busy;
    Container   *current;
    Dock        *dock;
} Crane;

struct Dock {
    int          id;
    bool         available;
    Ship        *current_ship;
    Crane       *cranes;
    int          num_cranes;
    pthread_mutex_t mutex;
    pthread_cond_t  ship_arrived;
};

typedef struct {
    Ship    *ships[MAX_SHIPS];
    uint32_t count;
    pthread_mutex_t mutex;
} ShipQueue;

typedef struct {
    Container       *containers[MAX_CONTAINERS];
    uint32_t         front;
    uint32_t         rear;
    _Atomic uint32_t count;
    pthread_mutex_t  mutex;
    sem_t            empty;
    sem_t            full;
} Yard;

typedef struct {
    int32_t      id;
    _Atomic bool available;
} Truck;

typedef struct {
    Dock      docks[MAX_DOCKS];
    Truck     trucks[MAX_TRUCKS];
    uint32_t  num_docks;
    uint32_t  num_trucks;
    ShipQueue waiting_ships;
    sem_t     ships_waiting;
    sem_t     docks_available;
} Port;

extern Port port;
extern Yard yard;
extern struct timespec sim_start_time;

extern char event_log[MAX_EVENT_LINES][256];
extern int event_head;
extern int event_count;
extern pthread_mutex_t event_mutex;

extern pthread_mutex_t truck_pool_mutex;
extern pthread_cond_t  truck_available_cond;

extern _Atomic bool sim_running;
extern _Atomic int  g_total_unloaded;
extern _Atomic int  g_ships_done;
extern _Atomic int  g_to_yard;
extern _Atomic int  g_to_truck;
extern _Atomic int  g_yard_processed;

// utils.c
double sim_elapsed(void);
double fragility_multiplier(Fragility fragility);
const char *fragility_name(Fragility fragility);
const char *prio_name(CargoPriority priority);
const char *prio_color(CargoPriority priority);
const char *dest_name(Destination destionation);

// logger.c
void log_event(const char *color, const char *tag, const char *fmt, ...);

// trucks.c
int acquire_truck(bool block);
void release_truck(int truck_id);
void *truck_transport_thread(void *arg);

// generators.c
Ship *generate_random_ship(int new_id);

// scheduler.c
void *scheduler_thread(void *arg);

// cranes.c
void *crane_thread(void *arg);

// yard.c
void *yard_worker_thread(void *arg);

// dashboard.c
void *dashboard_thread(void *arg);