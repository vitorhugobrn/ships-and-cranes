#include "port_sim.h"

void *scheduler_thread(void *arg) {
    (void)arg;

    while (atomic_load(&sim_running)) {
        sem_wait(&port.ships_waiting);
        if (!atomic_load(&sim_running)) break;

        sem_wait(&port.docks_available);
        if (!atomic_load(&sim_running)) break;

        Dock *selected_dock = NULL;
        for (int i = 0; i < port.num_docks; i++) {
            pthread_mutex_lock(&port.docks[i].mutex);
            if (port.docks[i].available) {
                selected_dock = &port.docks[i];
                selected_dock->available = false;
                pthread_mutex_unlock(&port.docks[i].mutex);
                break;
            }

            pthread_mutex_unlock(&port.docks[i].mutex);
        }

        if (selected_dock == NULL) {
            sem_post(&port.docks_available);
            continue;
        }

        pthread_mutex_lock(&port.waiting_ships.mutex);
        int chosen_ship_index = -1;
        CargoPriority highest_priority = PRIO_GREEN;
        bool found = false;

        for (uint32_t i = 0; i < port.waiting_ships.count; i++) {
            Ship *ship = port.waiting_ships.ships[i];
            if (!found || ship->priority > highest_priority) {
                found = true;
                highest_priority = ship->priority;
                chosen_ship_index = (int)(i);
            }
        }

        Ship *target_ship = port.waiting_ships.ships[chosen_ship_index];

        port.waiting_ships.count--;
        if ((uint32_t)(chosen_ship_index) != port.waiting_ships.count) {
            port.waiting_ships.ships[chosen_ship_index] = port.waiting_ships.ships[port.waiting_ships.count];
        }
        pthread_mutex_unlock(&port.waiting_ships.mutex);

        pthread_mutex_lock(&selected_dock->mutex);
        selected_dock->current_ship = target_ship;
        pthread_mutex_unlock(&selected_dock->mutex);

        pthread_mutex_lock(&target_ship->lock);
        target_ship->is_docked = true;
        pthread_mutex_unlock(&target_ship->lock);

        pthread_mutex_lock(&selected_dock->mutex);
        pthread_cond_broadcast(&selected_dock->ship_arrived);
        pthread_mutex_unlock(&selected_dock->mutex);

        log_event(CLR_MAGENTA, "ESCALONADOR", "Navio %s#%d%s atracou na Doca %d (%s)", prio_color(target_ship->priority), target_ship->id, RST, selected_dock->id, prio_name(target_ship->priority));
    }

    return NULL;
}