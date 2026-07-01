#include "port_sim.h"

Port port;
Yard yard;

_Atomic bool sim_running      = true;
_Atomic int  g_total_unloaded = 0;
_Atomic int  g_ships_done     = 0;
_Atomic int  g_to_yard        = 0;
_Atomic int  g_to_truck       = 0;
_Atomic int  g_yard_processed = 0;

int main(void) {
    // printf("\033[?25l");
    // fflush(stdout);
    
    srand((unsigned)time(NULL));
    clock_gettime(CLOCK_MONOTONIC, &sim_start_time);

    yard.front = 0; 
    yard.rear = 0;
    atomic_store(&yard.count, 0);
    pthread_mutex_init(&yard.mutex, NULL);
    sem_init(&yard.empty, 0, MAX_CONTAINERS);
    sem_init(&yard.full,  0, 0);

    port.num_docks  = MAX_DOCKS;
    port.num_trucks = MAX_TRUCKS;
    sem_init(&port.ships_waiting,   0, 0);
    sem_init(&port.docks_available, 0, port.num_docks);
    port.waiting_ships.count = 0;
    pthread_mutex_init(&port.waiting_ships.mutex, NULL);

    int global_crane_id = 0;
    int cranes_allocated_per_dock = MAX_CRANES / MAX_DOCKS;

    for (int dock_index = 0; dock_index < MAX_DOCKS; dock_index++) {
        port.docks[dock_index].id           = dock_index;
        port.docks[dock_index].available    = true;
        port.docks[dock_index].current_ship = NULL;
        port.docks[dock_index].num_cranes   = cranes_allocated_per_dock;

        port.docks[dock_index].cranes = malloc(sizeof(Crane) * (size_t)cranes_allocated_per_dock);
        pthread_mutex_init(&port.docks[dock_index].mutex, NULL);
        pthread_cond_init(&port.docks[dock_index].ship_arrived, NULL);

        for (int crane_index = 0; crane_index < cranes_allocated_per_dock; crane_index++) {
            port.docks[dock_index].cranes[crane_index].id      = global_crane_id++;
            atomic_store(&port.docks[dock_index].cranes[crane_index].busy, false);
            port.docks[dock_index].cranes[crane_index].current = NULL;
            port.docks[dock_index].cranes[crane_index].dock    = &port.docks[dock_index];
            pthread_create(&port.docks[dock_index].cranes[crane_index].thread, NULL,
                           crane_thread, &port.docks[dock_index].cranes[crane_index]);
        }
    }

    for (int t = 0; t < MAX_TRUCKS; t++) {
        port.trucks[t].id = t;
        atomic_store(&port.trucks[t].available, true);
    }

    pthread_t dash_render_thread;
    pthread_create(&dash_render_thread, NULL, dashboard_thread, NULL);

    pthread_t docking_scheduler_thread;
    pthread_create(&docking_scheduler_thread, NULL, scheduler_thread, NULL);

    pthread_t yard_workers[MAX_YARD_WORKERS];
    for (int i = 0; i < MAX_YARD_WORKERS; i++) {
        pthread_create(&yard_workers[i], NULL, yard_worker_thread, (void*)(intptr_t)i);
    }

    int total_ships_to_simulate = 128;
    Ship* simulated_ships[MAX_SHIPS];
    
    int next_ship_to_generate = 0;
    int next_ship_to_arrive = 0;
    double next_spawn_time = 0.0;

    while (atomic_load(&g_ships_done) < total_ships_to_simulate) {
        double current_time = sim_elapsed();
        
        if (next_ship_to_generate < total_ships_to_simulate && current_time >= next_spawn_time) {
            simulated_ships[next_ship_to_generate] = generate_random_ship(next_ship_to_generate);
            simulated_ships[next_ship_to_generate]->arrival_time = current_time + simulated_ships[next_ship_to_generate]->arrival_delay;
            
            next_ship_to_generate++;
            next_spawn_time = current_time + 0.5;
        }

        if (next_ship_to_arrive < next_ship_to_generate) {
            Ship* arriving_ship = simulated_ships[next_ship_to_arrive];
            if (current_time >= arriving_ship->arrival_time) {
                
                char ship_tag[16];
                snprintf(ship_tag, sizeof(ship_tag), "PORTO/NAVIO %d", arriving_ship->id);
                log_event(CLR_CYAN, ship_tag, "Chegou. Prioridade %s%s%s, %d conteineres",
                    prio_color(arriving_ship->priority), prio_name(arriving_ship->priority), RST,
                    arriving_ship->num_containers
                );

                pthread_mutex_lock(&port.waiting_ships.mutex);
                port.waiting_ships.ships[port.waiting_ships.count++] = arriving_ship;
                pthread_mutex_unlock(&port.waiting_ships.mutex);

                sem_post(&port.ships_waiting);
                next_ship_to_arrive++;
            }
        }

        usleep(10000);
    }

    /* ---- Processo de Desligamento da Simulação ---- */
    atomic_store(&sim_running, false);

    pthread_join(dash_render_thread, NULL); 

    sem_post(&port.ships_waiting);
    sem_post(&port.docks_available);

    for (int d = 0; d < port.num_docks; d++) {
        pthread_mutex_lock(&port.docks[d].mutex);
        pthread_cond_broadcast(&port.docks[d].ship_arrived);
        pthread_mutex_unlock(&port.docks[d].mutex);
    }
    for (int i = 0; i < MAX_YARD_WORKERS; i++) sem_post(&yard.full);

    usleep(300000);

    printf("\033[2J\033[H");
    printf("%s======================================================================%s\n", CLR_CYAN, RST);
    printf("%s                    SIMULACAO CONCLUIDA%s\n", BOLD, RST);
    printf("%s======================================================================%s\n\n", CLR_CYAN, RST);
    printf("  Tempo total:              %s%6.1fs%s\n", CLR_YELLOW, sim_elapsed(), RST);
    printf("  Navios processados:       %s%d%s\n", CLR_MAGENTA, atomic_load(&g_ships_done), RST);
    printf("  Conteineres descarregados:%s%d%s\n", CLR_GREEN, atomic_load(&g_total_unloaded), RST);
    printf("    -> Patio:               %s%d%s (processados: %d)\n", CLR_GREEN, atomic_load(&g_to_yard), RST, atomic_load(&g_yard_processed));
    printf("    -> Caminhao:            %s%d%s\n", CLR_YELLOW, atomic_load(&g_to_truck), RST);
    printf("  Conteineres no patio:     %s%d%s / %d\n\n", CLR_GREEN, atomic_load(&yard.count), RST, MAX_CONTAINERS);
    printf("%s======================================================================%s\n", CLR_CYAN, RST);

    pthread_join(docking_scheduler_thread, NULL);

    for (int i = 0; i < MAX_YARD_WORKERS; i++) 
        pthread_join(yard_workers[i], NULL);

    for (int d = 0; d < port.num_docks; d++)
        for (int c = 0; c < port.docks[d].num_cranes; c++)
            pthread_join(port.docks[d].cranes[c].thread, NULL);

    for (int i = 0; i < total_ships_to_simulate; i++) {
        if (simulated_ships[i]) {
            pthread_mutex_destroy(&simulated_ships[i]->lock);
            pthread_cond_destroy(&simulated_ships[i]->unloaded);
            free(simulated_ships[i]->containers);
            free(simulated_ships[i]);
        }
    }
    for (int d = 0; d < MAX_DOCKS; d++) {
        free(port.docks[d].cranes);
        pthread_mutex_destroy(&port.docks[d].mutex);
        pthread_cond_destroy(&port.docks[d].ship_arrived);
    }
    pthread_mutex_destroy(&yard.mutex);
    sem_destroy(&yard.empty); sem_destroy(&yard.full);
    sem_destroy(&port.ships_waiting); sem_destroy(&port.docks_available);
    pthread_mutex_destroy(&port.waiting_ships.mutex);

    return 0;
}