#include "port_sim.h"

Ship *generate_random_ship(int new_id) {
    Ship *new_ship = (Ship *)(malloc(sizeof(Ship)));
    if (!new_ship) { 
        perror("malloc ship"); 
        exit(EXIT_FAILURE);
    }

    new_ship->id                   = new_id;
    new_ship->priority             = (CargoPriority)(rand() % 3);
    new_ship->arrival_delay        = (uint32_t)(rand() % 5);
    new_ship->arrival_time         = 0.0;
    new_ship->num_containers       = (uint32_t)(rand() % 10) + 2;
    new_ship->containers_remaining = (int)new_ship->num_containers;
    new_ship->is_docked            = false;

    new_ship->containers = (Container *)(malloc(sizeof(Container) * new_ship->num_containers));
    if (!new_ship->containers) {
        perror("malloc containers");
        exit(EXIT_FAILURE);
    }

    for (uint32_t i = 0; i < new_ship->num_containers; i++) {
        new_ship->containers[i].id          = i;
        new_ship->containers[i].ship_id     = (uint32_t)new_ship->id;
        new_ship->containers[i].fragility   = (Fragility)(rand() % 3);
        new_ship->containers[i].priority    = (CargoPriority)(rand() % 3);
        new_ship->containers[i].destination = (Destination)(rand() % 2);
        new_ship->containers[i].state       = CONTAINER_WAITING;
        new_ship->containers[i].unload_time = T_BASE_SIM * TIME_SCALE * fragility_multiplier(new_ship->containers[i].fragility);
    }

    pthread_mutex_init(&new_ship->lock, NULL);
    pthread_cond_init(&new_ship->unloaded, NULL);
    return new_ship;
}