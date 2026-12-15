#ifndef PROTOCOL_H
#define PROTOCOL_H
#include <stddef.h>
#include <stdint.h>

#define MAX_PLAYERS 32

#define TICKRATE 128
#define TICK_NS  (1000000000 / (TICKRATE))
#define TICK_DT  (1.0f / (TICKRATE))

typedef enum {
    LEAVE = 0,
    JOIN = 1,
    MOVE = 2, 
    SNAPSHOT = 3,
} pcktid_t;

typedef enum {BTN_CROUCH = 1, BTN_JUMP = 2} clbutton_t; // bit flags, they get OR'd into pckt_move_t.buttons

typedef struct {
    uint8_t type;
    char name[32];
} pckt_join_t;

typedef struct {
    uint8_t type;
} pckt_leave_t;

typedef struct {
   uint8_t  type;
   uint8_t  buttons; // buttons pressed (jump, crouch and whatever else i add in the future)
   int8_t   side; // goes from 1 to -1
   int8_t   forwrd; // same as above
   uint32_t seq; // the order of the packet
   float    yaw;  // camera shit
   float    pitch;
} pckt_move_t;

typedef struct {
    uint8_t slot;
    uint8_t flags;
    float   pos[3];
    float   vel[3];
} pckt_pstate_t;

typedef struct {
    uint8_t  type;
    uint8_t  count;
    uint8_t  yourslot;
    uint32_t ack;
    uint64_t tick;
    pckt_pstate_t players[MAX_PLAYERS];
} pckt_snapshot_t;

#define PSTATE_GROUNDED 1

#define SNAPSHOT_SIZE(count) (offsetof(pckt_snapshot_t, players) + (count) * sizeof(pckt_pstate_t))

#endif
