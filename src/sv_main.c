#include <bits/time.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#include "net.h"
#include "server.h"
#include "protocol.h"

static int64_t get_time_ns() {
    struct timespec t; // time
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec*1000000000+t.tv_nsec;
} 

static int SV_FindSlot(client_t *slots, int maxplayers, const struct sockaddr_in *from) {
    for (int i = 0; i < maxplayers; i++) {
        if (slots[i].state == CONNECTED &&
            slots[i].addr.sin_addr.s_addr == from->sin_addr.s_addr &&
            slots[i].addr.sin_port == from->sin_port) return i;
    }
    return -1;
}

static void SV_HandleJoin(client_t *slots, int maxplayers, const struct sockaddr_in *from, const pckt_join_t *j, int64_t now)
{
    if (SV_FindSlot(slots, maxplayers, from) >= 0) {
        printf("player is already present\n");
        return;
    }

    for (int i = 0; i < maxplayers; i++) {
        if (slots[i].state != FREE) continue;

        slots[i].state = CONNECTED;
        slots[i].addr = *from;
        snprintf(slots[i].name, sizeof slots[i].name, "%.*s", (int)sizeof j->name, j->name);
        slots[i].lastmsg = now;
        return;
    }

    printf("server is full\n");
}

static void SV_HandleMove(client_t *slots, int maxplayers, const struct sockaddr_in *from, const pckt_move_t *m, int64_t now)
{
    int s = SV_FindSlot(slots, maxplayers, from);
    if (s < 0) return;

    slots[s].lastmsg = now;

    if ((int32_t)(m->seq - slots[s].lastseq) <= 0) return;

    slots[s].lastseq = m->seq;
    slots[s].cmd = *m;

    bool jump   = m->buttons & BTN_JUMP;
    bool crouch = m->buttons & BTN_CROUCH;

    UpdateBody(&slots[s].body, TICK_DT, m->yaw, m->side, m->forwrd, jump, crouch);
}

static void SV_SendSnapshots(int sockfd, client_t *slots, int maxplayers, uint64_t tc)
{
    pckt_snapshot_t snap = {0};
    snap.type = SNAPSHOT;
    snap.tick = tc;

    for (int i = 0; i < maxplayers; i++) {
        if (slots[i].state != CONNECTED) continue;

        pckt_pstate_t *p = &snap.players[snap.count++];

        p->slot   = (uint8_t)i;
        p->flags  = slots[i].body.isGrounded ? PSTATE_GROUNDED : 0;
        p->pos[0] = slots[i].body.position.x;
        p->pos[1] = slots[i].body.position.y;
        p->pos[2] = slots[i].body.position.z;
        p->vel[0] = slots[i].body.velocity.x;
        p->vel[1] = slots[i].body.velocity.y;
        p->vel[2] = slots[i].body.velocity.z;
    }

    if (snap.count == 0) return;

    size_t size = SNAPSHOT_SIZE(snap.count);

    for (int i = 0; i < maxplayers; i++) {
        if (slots[i].state != CONNECTED) continue;

        snap.yourslot = (uint8_t)i;
        snap.ack = slots[i].lastseq;

        sendto(sockfd, &snap, size, 0, (struct sockaddr *)&slots[i].addr, sizeof slots[i].addr);
    }
}

static void SV_ReadPackets(int sockfd, client_t *slots, int maxplayers, int64_t now)
{
    char buf[1400];

    for (;;) {
        struct sockaddr_in from;
        socklen_t fromlen = sizeof from;

        ssize_t n = recvfrom(sockfd, buf, sizeof buf, MSG_DONTWAIT, (struct sockaddr *)&from, &fromlen);
        if (n < 1) break;

        switch ((uint8_t)buf[0]) {
            case JOIN: {
                if (n < (ssize_t)sizeof(pckt_join_t)) break;

                pckt_join_t j;
                memcpy(&j, buf, sizeof j);
                SV_HandleJoin(slots, maxplayers, &from, &j, now);
                break;
            }
            case MOVE: {
                if (n < (ssize_t)sizeof(pckt_move_t)) break;

                pckt_move_t m;
                memcpy(&m, buf, sizeof m);
                SV_HandleMove(slots, maxplayers, &from, &m, now);
                break;
            }
        }
    }
}


void SV_main(char *ip, int port, int maxplayers, int gamemode)
{
    struct timespec tick;
    uint64_t tc = 0; // tick count
    int playercount = 0;
    

    if (maxplayers < 1 || maxplayers > MAX_PLAYERS) {
        fprintf(stderr, "maxplayers must be between 1 and %d\n", MAX_PLAYERS);
        return;
    }

    int sockfd = NET_StartSocket(ip, port);
    if (sockfd < 0) return;

    client_t slots[maxplayers]; // one slot per allowed player
    for (int i = 0; i < maxplayers; i++) slots[i].state = FREE; // initializes the slots

    for (;;) {
        int64_t tf = get_time_ns();

        SV_ReadPackets(sockfd, slots, maxplayers, tf);
        SV_SendSnapshots(sockfd, slots, maxplayers, tc);

        // counts the players
        playercount = 0; 
        for (int i = 0; i < maxplayers; i++) {
            if (slots[i].state == CONNECTED) {
                playercount ++;
            }
        }

        for (int i = 0; i < maxplayers; i++) {
            if ( (tf - slots[i].lastmsg) > 5000000000 ){
                slots[i] = (client_t){0}; // bruh i could just have done this from the start
            }

        }

        // BELLOW THIS JUST ENDS THE TICK
        int64_t tl = get_time_ns();
        int64_t delta = tl - tf;
        int64_t remaning = TICK_NS - delta;

        if (remaning > 0) {
            tick.tv_sec = remaning / 1000000000;
            tick.tv_nsec = remaning % 1000000000;
            //printf("tick time: %.3f ms | waiting time: %.3f ms | playercount: %i, maxplayers: %i | tick: %lu |\n", delta / 1e6, remaning / 1e6, playercount, maxplayers, tc);
            nanosleep(&tick, NULL);
        }else {
            printf("compra um server novo, seu pobre\n");
        }
        tc ++;
    }
    close(sockfd);
}
