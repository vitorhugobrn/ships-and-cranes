#include "port_sim.h"

#include "pthread.h"

pthread_mutex_t truck_pool_mutex     = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  truck_available_cond = PTHREAD_COND_INITIALIZER;

int acquire_truck(bool block) {
    int chosen_truck_id = -1;
    pthread_mutex_lock(&truck_pool_mutex);

    while (true) {
        for (int i = 0; i < MAX_TRUCKS; i++) {
            if (port.trucks[i].available) {
                port.trucks[i].available = false;
                chosen_truck_id = i;
                break;
            }
        }

        if (chosen_truck_id != -1) break;
        if (!block || !atomic_load(&sim_running)) break;

        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_nsec += 100000000L; 
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000L;
        }
        pthread_cond_timedwait(&truck_available_cond, &truck_pool_mutex, &ts);
    }

    pthread_mutex_unlock(&truck_pool_mutex);
    return chosen_truck_id;
}

void release_truck(int truck_id) {
    pthread_mutex_lock(&truck_pool_mutex);
    port.trucks[truck_id].available = true;
    pthread_cond_signal(&truck_available_cond);
    pthread_mutex_unlock(&truck_pool_mutex);
}

void *truck_transport_thread(void *arg) {
    int dispatched_truck_id = (int)(intptr_t)arg;
    usleep((unsigned)(T_BASE_SIM * TIME_SCALE * 1.5 * 1e6));

    char truck_log_tag[20];
    snprintf(truck_log_tag, sizeof(truck_log_tag), "CAMINHAO %d", dispatched_truck_id);
    log_event(CLR_YELLOW, truck_log_tag, "Entrega concluida, retornando ao Porto");

    release_truck(dispatched_truck_id);
    return NULL;
}