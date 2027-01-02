#include "render_visibility.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static TrackPose pose(float x, float y, float z)
{
    TrackPose result;
    memset(&result, 0, sizeof(result));
    result.position[0] = x;
    result.position[1] = y;
    result.position[2] = z;
    result.forward[2] = -1.0f;
    result.right[0] = 1.0f;
    result.up[1] = 1.0f;
    return result;
}

int main(void)
{
    const TrackPose player = pose(0.0f, 0.0f, 0.0f);
    TrackPose npc = pose(20.0f, 0.0f, -100.0f);
    assert(render_visibility_npc(&player, &npc, 100.0f));

    npc = pose(140.0f, 0.0f, -100.0f);
    assert(!render_visibility_npc(&player, &npc, 100.0f));

    npc = pose(0.0f, 0.0f, 12.0f);
    assert(!render_visibility_npc(&player, &npc, -20.0f));

    npc = pose(0.0f, 0.0f, 4.0f);
    assert(render_visibility_npc(&player, &npc, -4.0f));

    npc = pose(0.0f, 0.0f, -260.0f);
    assert(!render_visibility_npc(&player, &npc, 240.0f));

    TrackPose rotated_player = pose(0.0f, 0.0f, 0.0f);
    rotated_player.forward[0] = 1.0f;
    rotated_player.forward[2] = 0.0f;
    rotated_player.right[0] = 0.0f;
    rotated_player.right[2] = 1.0f;
    npc = pose(100.0f, 0.0f, 12.0f);
    assert(render_visibility_npc(&rotated_player, &npc, 100.0f));


    /* The conservative near/far limits include their exact boundaries. */
    npc = pose(0.0f, 0.0f, 11.0f);
    assert(render_visibility_npc(&player, &npc, -11.0f));
    npc = pose(0.0f, 0.0f, -220.0f);
    assert(render_visibility_npc(&player, &npc, 220.0f));
    assert(!render_visibility_npc(&player, &npc, 220.01f));

    /* Invalid pose data must never leak into GPU vertex transforms. */
    npc = pose(0.0f, 0.0f, -100.0f);
    npc.position[0] = NAN;
    assert(!render_visibility_npc(&player, &npc, 100.0f));
    npc = pose(0.0f, 0.0f, -100.0f);
    TrackPose invalid_player = player;
    invalid_player.forward[2] = INFINITY;
    assert(!render_visibility_npc(&invalid_player, &npc, 100.0f));
    invalid_player = player;
    invalid_player.right[0] = NAN;
    assert(!render_visibility_npc(&invalid_player, &npc, 100.0f));

    puts("NPC camera-frustum visibility tests passed.");
    return 0;
}
