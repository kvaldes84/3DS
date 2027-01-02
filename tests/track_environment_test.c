#include "environment.h"
#include "track.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    static const char* const track_ids[] =
    {
        "north_ridge_circuit",
        "long_beach_1983",
        "laguna_seca_1987",
        "mesa_run_desert"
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
        assert(track_sample(0.0f, 0.0f, &pose));
        assert(environment_init());
        assert(environment_get_vertex_count() > 0u);
        assert(environment_get_ground_vertex_count() > 0u);
        assert(environment_get_ground_vertex_count() <=
               environment_get_vertex_count());
        assert(environment_get_shadow_casters(&shadow_count) != NULL);
        assert(shadow_count > 0u);

        printf("%s: %.1fm, %zu environment vertices, %zu shadow casters\n",
               track_get_name(), track_get_length(),
               environment_get_vertex_count(), shadow_count);

        environment_exit();
        track_exit();
    }

    puts("Track/environment integration tests passed.");
    return 0;
}
