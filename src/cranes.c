#include "port_sim.h"

void *crane_thread(void *arg) {
    Crane *current_crane = (Crane *)(arg);
    Dock  *assigned_dock = current_crane->dock;

    while (atomic_load(&sim_running)) {
        pthread_mutex_lock(&assigned_dock->mutex);

        while((assigned_dock->available || assigned_dock->current_ship == NULL) && atomic_load(&sim_running)) {
            pthread_cond_wait(&assigned_dock->ship_arrived, &assigned_dock->mutex);
        }

        if (!atomic_load(&sim_running)) {
            pthread_mutex_unlock(&assigned_dock->mutex);
            break;
        }

        Ship *docked_ship = assigned_dock->current_ship;
        pthread_mutex_unlock(&assigned_dock->mutex);

        while (true) {
            Container     *target_container = NULL;
            int           best_container_index = -1;
            CargoPriority best_container_priority = PRIO_GREEN;
            bool          found_any_waiting = false;

            pthread_mutex_lock(&docked_ship->lock);
            for (uint32_t container_idx = 0; container_idx < docked_ship->num_containers; container_idx++) {
                if (docked_ship->containers[container_idx].state == CONTAINER_WAITING) {
                    if (!found_any_waiting || docked_ship->containers[container_idx].priority > best_container_priority) {
                        found_any_waiting = true;
                        best_container_priority = docked_ship->containers[container_idx].priority;
                        best_container_index = (int)container_idx;
                    }
                }
            }
            if (best_container_index != -1) {
                target_container = &docked_ship->containers[best_container_index];
                target_container->state = CONTAINER_UNLOADING;
            }
            pthread_mutex_unlock(&docked_ship->lock);

            if (target_container == NULL) {
                pthread_mutex_lock(&docked_ship->lock);
                if (docked_ship->containers_remaining > 0) {
                    pthread_cond_wait(&docked_ship->unloaded, &docked_ship->lock);
                }
                pthread_mutex_unlock(&docked_ship->lock);
                break;
            }

            atomic_store(&current_crane->busy, true);

            char crane_tag[20];
            snprintf(crane_tag, sizeof(crane_tag), "GUINDASTE %d", current_crane->id);
            log_event(CLR_YELLOW, crane_tag,
                "Cont %d Navio %d [%s%s%s frag:%s] -> %s",
                target_container->id, docked_ship->id,
                prio_color(target_container->priority), prio_name(target_container->priority), RST,
                fragility_name(target_container->fragility),
                dest_name(target_container->destination)
            );

            usleep((unsigned)(target_container->unload_time * 1e6));

            bool dispatched_to_truck = false;

            if (target_container->destination == DEST_TRUCK) {
                int chosen_truck_id = acquire_truck(false);
                
                if (chosen_truck_id != -1) {
                    target_container->state = CONTAINER_FINISHED;
                    log_event(CLR_YELLOW, crane_tag, "Carregou cont %d no Caminhao %d", target_container->id, chosen_truck_id);

                    pthread_t truck_thread;
                    pthread_attr_t thread_attributes;
                    pthread_attr_init(&thread_attributes);
                    pthread_attr_setdetachstate(&thread_attributes, PTHREAD_CREATE_DETACHED);

                    int rc = pthread_create(&truck_thread, &thread_attributes, truck_transport_thread, (void*)(intptr_t)chosen_truck_id);
                    pthread_attr_destroy(&thread_attributes);

                    if (rc == 0) {
                        atomic_fetch_add(&g_to_truck, 1);
                        dispatched_to_truck = true;
                    } else {
                        log_event(CLR_RED, crane_tag, "FALHA ao criar thread do caminhao %d", chosen_truck_id);
                        release_truck(chosen_truck_id);
                    }
                } else {
                    log_event(CLR_YELLOW, crane_tag, "Sem caminhoes, cont %d indo para o patio", target_container->id);
                }
            }

            if (!dispatched_to_truck) {
                sem_wait(&yard.empty);
                pthread_mutex_lock(&yard.mutex);
                yard.containers[yard.rear] = target_container;
                yard.rear = (yard.rear + 1 ) % MAX_CONTAINERS;
                atomic_fetch_add(&yard.count, 1);
                target_container->state = CONTAINER_FINISHED;
                pthread_mutex_unlock(&yard.mutex);
                sem_post(&yard.full);
                atomic_fetch_add(&g_to_yard, 1);
            }

            atomic_fetch_add(&g_total_unloaded, 1);
            atomic_store(&current_crane->busy, false);

            pthread_mutex_lock(&docked_ship->lock);
            docked_ship->containers_remaining--;
            bool ship_completely_empty = (docked_ship->containers_remaining == 0);

            pthread_cond_broadcast(&docked_ship->unloaded);
            pthread_mutex_unlock(&docked_ship->lock);

            if (ship_completely_empty) {
                atomic_fetch_add(&g_ships_done, 1);

                pthread_mutex_lock(&assigned_dock->mutex);
                assigned_dock->current_ship = NULL;
                assigned_dock->available    = true;
                pthread_mutex_unlock(&assigned_dock->mutex);

                sem_post(&port.docks_available);
            }
        }
    }

    return NULL;
}