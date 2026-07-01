#include "port_sim.h"

void draw_bar(int done, int total, int width) {
    printf("[");
    if (total <= 0) {
        for (int i = 0; i < width; i++) printf(" ");
        printf("]");
        return;
    }
    int filled = (done * width) / total;
    for (int i = 0; i < width; i++) {
        if (i < filled) printf("%s#%s", CLR_GREEN, RST);
        else printf("%s.%s", CLR_GRAY, RST);
    }
    printf("]");
}

void *dashboard_thread(void *arg) {
    (void)arg;
    while (atomic_load(&sim_running)) {
        usleep(33000);
        if (!atomic_load(&sim_running)) break;

        printf("\033[H");
        printf("%s======================================================================%s\033[K\n", CLR_CYAN, RST);
        printf("%s  SIMULACAO DE PORTO%s | T:%s%6.1fs%s | Cont:%s%d%s | Navios:%s%d%s\033[K\n",
               BOLD, RST, CLR_YELLOW, sim_elapsed(), RST,
               CLR_GREEN, atomic_load(&g_total_unloaded), RST,
               CLR_MAGENTA, atomic_load(&g_ships_done), RST);
        printf("%s======================================================================%s\033[K\n", CLR_CYAN, RST);

        printf("\n%s  DOCAS:%s\033[K\n", BOLD, RST);
        for (int d = 0; d < port.num_docks; d++) {
            pthread_mutex_lock(&port.docks[d].mutex);
            Ship *ship = port.docks[d].current_ship;
            bool avail = port.docks[d].available;

            int ship_id = -1, rem = 0, tot = 0;
            CargoPriority prio = PRIO_GREEN;

            if (ship && !avail) {
                pthread_mutex_lock(&ship->lock);
                ship_id = ship->id; rem = ship->containers_remaining; tot = (int)ship->num_containers; prio = ship->priority;
                pthread_mutex_unlock(&ship->lock);
            }

            bool crane_busy[MAX_CRANES];
            int crane_ids[MAX_CRANES];
            int ncranes = port.docks[d].num_cranes;
            for (int c = 0; c < ncranes; c++) {
                crane_busy[c] = atomic_load(&port.docks[d].cranes[c].busy);
                crane_ids[c] = port.docks[d].cranes[c].id;
            }
            pthread_mutex_unlock(&port.docks[d].mutex);

            printf("  %sD%d%s ", CLR_BLUE, d, RST);
            if (ship_id >= 0) {
                int done = tot - rem;
                const char* pc = prio_color(prio);
                printf("Navio %s#%d%s %s[%s]%s ", pc, ship_id, RST, pc, prio_name(prio), RST);
                draw_bar(done, tot, 14);
                printf(" %d/%d | ", done, tot);
                for (int c = 0; c < ncranes; c++) {
                    if (crane_busy[c]) printf("%sG%d*%s ", CLR_YELLOW, crane_ids[c], RST);
                    else printf("%sG%d %s", CLR_GRAY, crane_ids[c], RST);
                }
            } else {
                printf("%s--- LIVRE ---%s", CLR_GRAY, RST);
            }
            printf("\033[K\n");
        }

        int avail_trucks = 0;
        pthread_mutex_lock(&truck_pool_mutex);
        for (int i = 0; i < MAX_TRUCKS; i++) if (port.trucks[i].available) avail_trucks++;
        pthread_mutex_unlock(&truck_pool_mutex);

        pthread_mutex_lock(&port.waiting_ships.mutex);
        int waiting = (int)port.waiting_ships.count;
        Ship* disp[8];
        int lim = waiting < 8 ? waiting : 8;
        for (int i = 0; i < lim; i++) disp[i] = port.waiting_ships.ships[i];
        pthread_mutex_unlock(&port.waiting_ships.mutex);

        printf("\033[K\n  %sSTATUS:%s Patio:%s%3d%s/%d | Cam:%s%2d%s/%d | Fila:%s%d%s | Feitos:%s%d%s | Y:%d T:%d | YProc:%d\033[K\n",
               BOLD, RST, CLR_GREEN, atomic_load(&yard.count), RST, MAX_CONTAINERS,
               CLR_YELLOW, avail_trucks, RST, MAX_TRUCKS, CLR_RED, waiting, RST,
               CLR_MAGENTA, atomic_load(&g_ships_done), RST,
               atomic_load(&g_to_yard), atomic_load(&g_to_truck), atomic_load(&g_yard_processed));

        if (lim > 0) {
            printf("  %sFILA:%s ", BOLD, RST);
            for (int i = 0; i < lim; i++) {
                printf("%sN%d(P%d)%s ", prio_color(disp[i]->priority), disp[i]->id, disp[i]->priority, RST);
            }
            if (waiting > 8) printf("...");
            printf("\033[K\n");
        }

        printf("\033[K\n  %sEVENTOS RECENTES:%s\033[K\n", BOLD, RST);
        pthread_mutex_lock(&event_mutex);
        int start = (event_count < MAX_EVENT_LINES) ? 0 : event_head;
        int cnt = (event_count < MAX_EVENT_LINES) ? event_count : MAX_EVENT_LINES;
        for (int i = 0; i < cnt; i++) printf("  %s\033[K\n", event_log[(start + i) % MAX_EVENT_LINES]);
        if (cnt == 0) printf("  %s(aguardando...)%s\033[K\n", CLR_GRAY, RST);
        pthread_mutex_unlock(&event_mutex);

        printf("\033[K\n%s----------------------------------------------------------------------%s\033[K\n", CLR_GRAY, RST);
        printf("\033[J");
        fflush(stdout);
    }
    return NULL;
}