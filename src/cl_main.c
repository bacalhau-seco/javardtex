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
#include <string.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/socket.h>

#define SCREEN_W 1280
#define SCREEN_H 720

static const char *items[] = { "Singleplayer", "Multiplayer", "Quit" };
#define ITEM_COUNT ((int)(sizeof items / sizeof items[0]))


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
    if (state == CL_PLAYSINGLE) {
        CL_single();
    }
    if (state == CL_CONNECTING) {
        char *ip = "127.0.0.1";
        int port = 6969;
        CL_net(ip, port);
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

    DrawText("javardtex", SCREEN_W / 2 - MeasureText("javardtex", 60) / 2, top - 140, 60, RAYWHITE);
    for (int i = 0; i < ITEM_COUNT; i++) {
        Color c = (i == sel) ? YELLOW : GRAY;
        DrawText(items[i], SCREEN_W / 2 - MeasureText(items[i], font) / 2, top + i * step, font, c);
    }
    return picked;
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

    InputState in = GetInputState();
    look.x -= in.mouse.x * 0.003f;         // yaw, sens as a const for now
    look.y += in.mouse.y * 0.003f;         // pitch, Camera_Update negates + clamps it

    UpdateBody(&player, look.x, in.side, in.forward, in.jump, in.crouch);
    Camera_Update(&cam, &player, look, 0.0f);

    BeginMode3D(cam);
        DrawLevel();
    EndMode3D();

}

void CL_single() { // this is where the Singleplayer game runs,
                   // this should start an instance of the server in Singleplayer mode
                   // probably will have to use threads.
    pthread_t server;
    pthread_create(&server, NULL, SV_main, NULL);
    pthread_join(server, NULL);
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

    InputState in = GetInputState();
    pckt_move_t mv = {0};
    mv.type = MOVE;
    mv.seq = ++cl_seq;
    mv.side = (int8_t)in.side;
    mv.forwrd = (int8_t)in.forward;
    mv.buttons = (in.jump ? BTN_JUMP : 0) | (in.crouch ? BTN_CROUCH : 0);
    mv.yaw = look.x;
    mv.pitch = look.y;
    send(cl_sock, &mv, sizeof mv, 0);
    look.x -= in.mouse.x * 0.003f;
    look.y += in.mouse.y * 0.003f;

    UpdateBody(&player, look.x, in.side, in.forward, in.jump, in.crouch);
    Camera_Update(&cam, &player, look, 0.0f);

    BeginMode3D(cam);
        DrawLevel();
    EndMode3D();

}

void CL_net(const char *addr, const int port) {
    char buf[1400];
    pckt_join_t join = {.type = JOIN, .name = "player"};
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

    for (;;) { // TODO: actual game loop

        size_t n = recv(sockfd, buf, sizeof(buf), MSG_DONTWAIT); // recieves data from the server
        if (n>1) {
            switch ((uint8_t)buf[0]) { // will get the packet type
                case SNAPSHOT:
                    printf("snapshot recieved");
                    break;
            
            }
//            printf("%.*s", (int)n, buf); // basically this will print exactly the lenght of buf
                                                 // so it will read the precision size as n and print buf
                                                 // vim is so cool that it lets me right comments
                                                 // like this
                                                 // now this is a big ass comment

        }
    }
    close(sockfd);
}
