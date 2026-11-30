#include "pmove.h"
#include "raymath.h"

void Body_OnLand(Body *body)
{
    Vector3 hvel = {.x=body->velocity.x, .y=body->velocity.y, .z=0.0f};
    float speed = Vector3Length(hvel);
    if (speed > JUMP_PENALTY)
    {
        hvel = Vector3Scale(hvel, (speed - JUMP_PENALTY) / speed);

        body->velocity.x = hvel.x;
        body->velocity.y = hvel.y;
    }
}

void UpdateBody(Body *body, float rot, char side, char forward, bool jumpPressed, bool crouchHold)
{
    Vector2 input = (Vector2){ (float)side, (float)forward }; // side = strafe input / forward = forward input
    if ((side != 0) && (forward != 0)) input = Vector2Normalize(input); // normalizes input

    float delta = GetFrameTime();

    if (!body->isGrounded) body->velocity.z -= GRAVITY*delta;

    if (body->isGrounded && jumpPressed)
    {
        body->velocity.z = JUMP_FORCE;
        body->isGrounded = false;
    }
    Vector3 front = {  cosf(rot), sinf(rot), 0.f };
    Vector3 right = {  sinf(rot), -cosf(rot), 0.f };

    Vector3 wishDir = (Vector3){ input.x*right.x + input.y*front.x, input.x*right.y + input.y*front.y, 0.0f }; // essentially "wishDir" from quake
    wishDir = Vector3Normalize(wishDir);
    body->dir = wishDir;
    
    Vector3 hvel = {body->velocity.x, body->velocity.y, 0.0f};

    if (body->isGrounded)
    {
        Vector3 wishveloc = Vector3Scale(body->dir, MAX_SPEED);
        float wishspd = Vector3Length(wishveloc);
        wishveloc = Vector3Normalize(wishveloc);

        float speed = Vector3Length(hvel);

        if (speed > 0.001f)
        {
            float friction = FRICTION;

            if (crouchHold)
                friction *= 2.0f;

            float control = speed < STOPSPEED ? STOPSPEED : speed;

            float newspeed = speed - delta * control * friction;

            if (newspeed < 0)
                newspeed = 0;

            float scale = newspeed / speed;

            body->velocity.x *= scale;
            body->velocity.y *= scale;
        }

        hvel = (Vector3){ body->velocity.x, body->velocity.y, 0.0f };

        float currentSpeed = Vector3DotProduct(hvel, wishveloc);

        float addSpeed = wishspd - currentSpeed;

        if (addSpeed > 0)
        {
            float accelSpeed = ACCEL * delta * wishspd;

            if (accelSpeed > addSpeed)
                accelSpeed = addSpeed;

            body->velocity.x += wishveloc.x * accelSpeed;
            body->velocity.y += wishveloc.y * accelSpeed;
        }
    }
    // RUNS ON AIR
    else {
        // does the same as VectorNormalize() in quake's code base
        Vector3 wishveloc = Vector3Scale(body->dir, MAX_SPEED);
        float wishspd = Vector3Length(wishveloc);
        wishveloc = Vector3Normalize(wishveloc);

        // limits the wishspd size
        if (wishspd > 30.0f)
            wishspd = 30.0f;

        float currentSpeed = Vector3DotProduct(hvel, wishveloc);
        float addSpeed = wishspd - currentSpeed;

        // prevents negative add speed
        if (addSpeed > 0)
        {
            float accel = AIR_ACCEL * MAX_SPEED * delta;

            if (accel > addSpeed)
                accel = addSpeed;

            hvel.x += wishveloc.x * accel;
            hvel.y += wishveloc.y * accel;
        }

        body->velocity.x = hvel.x;
        body->velocity.y = hvel.y;
    }
    body->position.x += body->velocity.x * delta;
    body->position.y += body->velocity.y * delta;
    body->position.z += body->velocity.z * delta;

    bool wasGrounded = body->isGrounded;

    if (body->position.z <= 0.0f)
    {
        body->position.z = 0.0f;
        body->velocity.z = 0.0f;
        body->isGrounded = true;
    }

    if (!wasGrounded && body->isGrounded)
    {
        Body_OnLand(body);
    }
}
