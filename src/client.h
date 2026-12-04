typedef enum {CL_MENU, CL_CONNECTING, CL_PLAYSINGLE, CL_PLAYMULTI} clstate_t;
typedef enum {BTN_CROUCH, BTN_JUMP} clbutton_t;

void CL_main();

int CL_title();

void CL_single();

void CL_multi();

void CL_net(const char *addr, const int port);
