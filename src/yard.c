#include "port_sim.h"

void *yard_worker_thread(void *arg) {
    int worker_id = (int)(intptr_t)(arg);
    char worker_tag[20];
    snprintf(worker_tag, sizeof(worker_tag), "PATIO W%d", worker_id);

    while (atomic_load(&sim_running)) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 50 * 1000000L;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++; 
            ts.tv_nsec -= 1000000000L;
        }

        if (sem_timedwait(&yard.full, &ts) == -1) {
            continue;
        }

        pthread_mutex_lock(&yard.mutex);
        if (atomic_load(&yard.count) == 0) {
            pthread_mutex_unlock(&yard.mutex);
            continue;
        }

        Container *target = yard.containers[yard.front];
        yard.front = (yard.front + 1) % MAX_CONTAINERS;
        atomic_fetch_sub(&yard.count, 1);
        pthread_mutex_unlock(&yard.mutex);

        log_event(CLR_GREEN, worker_tag, "Processando container %d do Navio %d", target->id, target->ship_id);
        usleep((unsigned)(T_BASE_SIM * TIME_SCALE * 0.8 * 1e6));

        if (target->destination == DEST_TRUCK) {
            int truck_id = acquire_truck(true);
            if (truck_id != -1) {
                log_event(CLR_GREEN, worker_tag, "Cont %d carregado no Caminhao %d", target->id, truck_id);
                pthread_t t;
                pthread_attr_t attr;
                pthread_attr_init(&attr);
                pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
                int rc = pthread_create(&t, &attr, truck_transport_thread, (void*)(intptr_t)truck_id);
                if (rc == 0) {
                    atomic_fetch_add(&g_to_truck, 1);
                    atomic_fetch_sub(&g_to_yard, 1);
                } else {
                    release_truck(truck_id);
                }
            }
        }

        atomic_fetch_add(&g_yard_processed, 1);
        sem_post(&yard.empty);
        log_event(CLR_GREEN, worker_tag, "Container %d armazenado", target->id);
    }

    return NULL;
}