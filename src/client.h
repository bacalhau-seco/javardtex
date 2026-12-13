typedef enum {CL_MENU, CL_CONNECTING, CL_PLAYSINGLE, CL_PLAYMULTI} clstate_t;
typedef enum {BTN_CROUCH = 1, BTN_JUMP = 2} clbutton_t; // bit flags, they get OR'd into pckt_move_t.buttons

void CL_main();

int CL_title();

int CL_prompt();

void CL_single();

void CL_multi();

void CL_net(const char *addr, const int port);
