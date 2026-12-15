#ifndef NET_H
#define NET_H

#include <arpa/inet.h>

#include "pmove.h"
#include "protocol.h"

// here i want to define the packets used by the network

// TODO: peer2peer chalange to validate players 

typedef enum {FREE, CONNECTED} slotstate_t; // possible client slot states
                                          // goal here is that the server will keep track of
                                          // which slots are free, which ones have players!
typedef struct {
    slotstate_t state;
    struct sockaddr_in addr;
    char name[32];
    double lastmsg; // timestamp of the last time client was pinged

    Body        body;
    pckt_move_t cmd;
    uint32_t    lastseq;
} client_t ; // this represents each server slot

int NET_StartSocket(const char *ip, int port);

#endif
