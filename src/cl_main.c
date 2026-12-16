#include "protocol.h"
#include "net.h"
#include "server.h"
#include "client.h"
#include "world.h"
#include "pmove.h"
#include "pcamera.h"
#include "pinput.h"
#include <bits/pthreadtypes.h>
#include <pthread.h>
#include <raylib.h>
#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/socket.h>

#define SCREEN_W 1280
#define SCREEN_H 720

static const char *items[] = { "Singleplayer", "Multiplayer", "Quit" };
#define ITEM_COUNT ((int)(sizeof items / sizeof items[0]))

static int cl_sock = -1;  // socket talking to the server, -1 when not connected
static uint32_t cl_seq = 0;
static float cl_acc = 0.0f;
static bool cl_jumppend = false; // move packet counter
static pckt_pstate_t cl_remote[MAX_PLAYERS];
static int cl_remotecount = 0;

static void *SV_thread(void *arg) { // pthread wrapper, the local server for singleplayer
    (void)arg;
    SV_main(IP, PORT, 1, GAMEMODE);
    return NULL;
}

static void CL_sendmove(const InputState *in, Vector2 look, bool jump)
{
    if (cl_sock < 0) return;

    pckt_move_t mv = {0};
    mv.type    = MOVE;
    mv.seq     = ++cl_seq;
    mv.side    = (int8_t)in->side;
    mv.forwrd  = (int8_t)in->forward;
    mv.buttons = (jump ? BTN_JUMP : 0) | (in->crouch ? BTN_CROUCH : 0);
    mv.yaw     = look.x;
    mv.pitch   = look.y;

    send(cl_sock, &mv, sizeof mv, 0);
}

static void CL_runtick(Body *player, const InputState *in, Vector2 look, bool jump)
{
    CL_sendmove(in, look, jump);
    UpdateBody(player, TICK_DT, look.x, in->side, in->forward, jump, in->crouch);
}

static void CL_writenet(Camera *cam, Body *player, Vector2 *look) {
    InputState in = GetInputState();
    look->x -= in.mouse.x * 0.003f;
    look->y += in.mouse.y * 0.003f;

    if (in.jump) cl_jumppend = true;

    cl_acc += GetFrameTime();

    while (cl_acc >= TICK_DT) {
        cl_acc -= TICK_DT;
        CL_runtick(player, &in, *look, cl_jumppend);
        cl_jumppend = false;
    }

    Camera_Update(cam, player, *look, 0.0f);
}

static void CL_applysnapshot(Body *player, const pckt_snapshot_t *snap)
{
    cl_remotecount = 0;

    for (int i = 0; i < snap->count; i++) {
        const pckt_pstate_t *p = &snap->players[i];

        if (p->slot != snap->yourslot) {
            cl_remote[cl_remotecount++] = *p;
            continue;
        }

        player->position = (Vector3){ p->pos[0], p->pos[1], p->pos[2] };
        player->velocity = (Vector3){ p->vel[0], p->vel[1], p->vel[2] };
        player->isGrounded = (p->flags & PSTATE_GROUNDED) != 0;
    }
}

static void CL_drawplayers(void)
{
    for (int i = 0; i < cl_remotecount; i++) {
        const pckt_pstate_t *p = &cl_remote[i];

        Vector3 center = { p->pos[0], p->pos[1], p->pos[2] + STAND_HEIGHT * 0.5f };

        DrawCubeWires(center, 32.0f, 32.0f, STAND_HEIGHT, RED);
    }
}

static void CL_readnet(Body *player)
{
    char buf[1400];

    if (cl_sock < 0) return;

    for (;;) {
        ssize_t n = recv(cl_sock, buf, sizeof buf, MSG_DONTWAIT);
        if (n < 1) break;

        switch ((uint8_t)buf[0]) {
            case SNAPSHOT: {
                if (n < (ssize_t)SNAPSHOT_SIZE(0)) break;

                pckt_snapshot_t snap = {0};
                memcpy(&snap, buf, (size_t)n < sizeof snap ? (size_t)n : sizeof snap);

                if (snap.count > MAX_PLAYERS) break;
                if (n < (ssize_t)SNAPSHOT_SIZE(snap.count)) break;

                CL_applysnapshot(player, &snap);
                break;
            }
        }
    }
}


void CL_main() {
    clstate_t state = CL_MENU;

    InitWindow(SCREEN_W, SCREEN_H, "javardtex");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(BLACK);

    if (state == CL_MENU) {
        switch (CL_title()) {
            case 0: state = CL_PLAYSINGLE; break;
            case 1: state = CL_CONNECTING; break;
            case 2: CloseWindow(); return;
        }
    }
    else if (state == CL_PLAYSINGLE) {
        CL_single();
    }
    else if (state == CL_CONNECTING) {
        switch (CL_prompt()) {
            case 1:
                if (cl_sock >= 0) state = CL_PLAYMULTI;
                else state = CL_MENU;
                break;
            case -1: state = CL_MENU; break;
        }
    }
    else if (state == CL_PLAYMULTI) {
        CL_multi();
    }

        EndDrawing();
    }
    CloseWindow();
}

int CL_title(){
    static int sel = 0;
    int picked = -1;

    if (IsKeyPressed(KEY_DOWN)) sel = (sel + 1) % ITEM_COUNT;
    if (IsKeyPressed(KEY_UP))   sel = (sel + ITEM_COUNT - 1) % ITEM_COUNT;
    if (IsKeyPressed(KEY_ENTER)) picked = sel;

    const int font = 40, step = 60;
    int top = SCREEN_H / 2 - (ITEM_COUNT * step) / 2;
    Vector2 mouse = GetMousePosition();

    DrawText("javardtex", SCREEN_W / 2 - MeasureText("javardtex", 60) / 2, top - 140, 60, RAYWHITE);
    for (int i = 0; i < ITEM_COUNT; i++) {
        int w = MeasureText(items[i], font);
        Rectangle box = { SCREEN_W / 2 - w / 2.0f, top + i * (float)step, w, font };

        if (CheckCollisionPointRec(mouse, box)) { // hovering moves the selection, same as the arrows
            sel = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) picked = i;
        }

        Color c = (i == sel) ? YELLOW : GRAY;
        DrawText(items[i], (int)box.x, (int)box.y, font, c);
    }
    return picked;
}

int CL_prompt() { // asks for the server address, returns 1 on connect try, -1 on cancel, 0 while typing
    static char addr[32] = IP;
    static int len = sizeof(IP) - 1;
    int port = PORT;

    for (int c = GetCharPressed(); c > 0; c = GetCharPressed()) {
        if (c >= 32 && c < 127 && len < (int)sizeof addr - 1) addr[len++] = (char)c;
    }
    if (IsKeyPressed(KEY_BACKSPACE) && len > 0) addr[--len] = 0;
    if (IsKeyPressed(KEY_ESCAPE)) return -1;

    DrawText("server address (ip or ip:port)", 40, SCREEN_H / 2 - 80, 30, GRAY);
    DrawText(addr, 40, SCREEN_H / 2 - 20, 40, RAYWHITE);

    if (!IsKeyPressed(KEY_ENTER)) return 0;

    char *colon = strchr(addr, ':'); // optional :port
    if (colon) {
        *colon = 0;
        port = atoi(colon + 1);
        if (port <= 0 || port > 65535) {
            *colon = ':';
            return 0;
        }
    }
    CL_net(addr, port);
    if (colon) *colon = ':';
    return 1;
}

void CL_multi() { // this is where the Multiplayer game runs,
    static int init = 0;
    static Camera cam;
    static Body player;
    static Vector2 look;

    if (!init) {
        cam.up = (Vector3){ 0.0f, 0.0f, 1.0f };
        cam.fovy = 90.0f;
        cam.projection = CAMERA_PERSPECTIVE;
        player.position = (Vector3){ 0.0f, 0.0f, 0.0f };
        DisableCursor();
        init = 1;
        return;
    }

    CL_readnet(&player);
    CL_writenet(&cam, &player, &look);
    BeginMode3D(cam);
        DrawLevel();
        CL_drawplayers();
    EndMode3D();

}

void CL_single() { // this is where the Singleplayer game runs,
                   // this should start an instance of the server in Singleplayer mode
                   // probably will have to use threads.
    static pthread_t server;
    static int init = 0;
    static Camera cam;
    static Body player;
    static Vector2 look;

    if (!init) {
        cam.up = (Vector3){ 0.0f, 0.0f, 1.0f };
        cam.fovy = 90.0f;
        cam.projection = CAMERA_PERSPECTIVE;
        player.position = (Vector3){ 0.0f, 0.0f, 0.0f };
        DisableCursor();
        pthread_create(&server, NULL, SV_thread, NULL); // local server, only started once
        pthread_detach(server);
        CL_net(IP, PORT);
        init = 1;
        return;
    }

    CL_readnet(&player);
    CL_writenet(&cam, &player, &look);

    BeginMode3D(cam);
        DrawLevel();
    EndMode3D();

}

void CL_net(const char *addr, const int port) {
    pckt_join_t join = {.type = JOIN, .name = "player"};
    if (cl_sock >= 0) return; // already connected

    int sockfd = NET_StartSocket(NULL, 0);
    if (sockfd < 0) return;
    printf("connecting to %s:%d\n", addr, port);

    // connect to the server
    struct sockaddr_in server = {0}; // idk what the 0 is btw
    server.sin_family = AF_INET; // use ipv4
    server.sin_port = htons(port); //  connects the specified port
    if (inet_pton(AF_INET, addr, &server.sin_addr) != 1) { // write the set IP to server.sin_addr so it can connect later in the code
        fprintf(stderr, "invalid server address: %s\n", addr);
        close(sockfd);
        return;
    }
    
    if (connect(sockfd, (struct sockaddr *) &server, sizeof(server)) < 0 ) { // connects to local socket which is pointing to the server
        perror("connect");
        close(sockfd);
        return;
    }

    send(sockfd, &join, sizeof(join), 0); // joins the game

    cl_sock = sockfd; // from here on CL_readnet() pumps the packets, one per frame
}
