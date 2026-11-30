#include <raylib.h>
#include <rlgl.h>
#include "world.h"

#define FLOOR_EXTENT 1000.0f
#define TILE_SIZE      64.0f

void DrawLevel(void)
{
    const int n = (int)(FLOOR_EXTENT / TILE_SIZE);


    rlPushMatrix();
    rlRotatef(90.0f, 1.0f, 0.0f, 0.0f);
    for (int y = -n; y < n; y++)
    {
        for (int x = -n; x < n; x++)
        {
            Color c = ((x + y) & 1) ? BLACK : WHITE;
            DrawPlane((Vector3){ x*TILE_SIZE, 0.0f, y*TILE_SIZE },
                      (Vector2){ TILE_SIZE, TILE_SIZE }, c);
        }
    }
    rlPopMatrix();
}
