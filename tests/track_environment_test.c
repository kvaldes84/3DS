#include "environment.h"
#include "track.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    static const char* const track_ids[] =
    {
        "north_ridge_circuit",
        "long_beach_1983",
        "laguna_seca_1987",
        "mesa_run_desert",
        "silverpine_pass"
    };

    for (size_t i = 0u; i < sizeof(track_ids) / sizeof(track_ids[0]); i++)
    {
        TrackPose pose;
        size_t shadow_count = 0u;

        track_exit();
        environment_exit();
        assert(track_select(track_ids[i]));
        assert(track_init());
        assert(track_get_length() > 3000.0f);
        assert(track_get_vertex_count() > 0u);
        assert(track_sample(0.0f, 0.0f, &pose));
        printf("Building environment for %s (%.1fm)\n",
               track_get_name(), track_get_length());
        fflush(stdout);
        if (!environment_init())
        {
            fprintf(stderr, "Environment init failed for %s: %zu vertices, overflow=%d\n",
                    track_ids[i], environment_debug_vertex_count(),
                    environment_debug_vertex_overflowed() ? 1 : 0);
            return 1;
        }
        assert(environment_get_vertex_count() > 0u);
        assert(environment_get_ground_vertex_count() > 0u);
        assert(environment_get_ground_vertex_count() <=
               environment_get_vertex_count());
        assert(environment_get_shadow_casters(&shadow_count) != NULL);
        assert(shadow_count > 0u);

        if (strcmp(track_ids[i], "silverpine_pass") == 0)
        {
            /* Keep headroom for future mountain scenery and prove the
               interpolated mountain ground profile has no large steps. */
            assert(track_get_vertex_count() < 45000u);
            assert(environment_get_vertex_count() < 50000u);
            assert(shadow_count < 256u);

            float previous_height = 0.0f;
            bool have_previous_height = false;
            for (float distance = 0.0f;
                 distance <= track_get_length();
                 distance += 20.0f)
            {
                TrackPose sample;
                assert(track_sample(distance, 0.0f, &sample));
                const float x = sample.position[0] +
                    sample.right[0] * 40.0f;
                const float z = sample.position[2] +
                    sample.right[2] * 40.0f;
                const float height = track_ground_height(x, z);
                if (have_previous_height)
                    assert(fabsf(height - previous_height) < 10.0f);
                previous_height = height;
                have_previous_height = true;
            }
        }

        printf("%s: %.1fm, %zu track vertices, %zu environment vertices, "
               "%zu shadow casters\n",
               track_get_name(), track_get_length(),
               track_get_vertex_count(),
               environment_get_vertex_count(), shadow_count);

        environment_exit();
        track_exit();
    }

    puts("Track/environment integration tests passed.");
    return 0;
}
