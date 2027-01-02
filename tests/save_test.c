#include "save.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define LEGACY_TRACK_COUNT 4u

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[LEGACY_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[LEGACY_TRACK_COUNT][3u];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[LEGACY_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[3u];
    uint32_t selected_vehicle;
    uint32_t selected_paint[3u];
    uint32_t checksum;
} LegacySaveDataV2;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[LEGACY_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[LEGACY_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[LEGACY_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} LegacySaveDataV3;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} LegacySaveDataV4;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_TRACK_COUNT];
    SaveSprintRecord sprint[SAVE_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} LegacySaveDataV5;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_TRACK_COUNT];
    SaveSprintRecord sprint[SAVE_TRACK_COUNT];
    SaveEliminationRecord elimination[SAVE_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} LegacySaveDataV6;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_TRACK_COUNT];
    SaveSprintRecord sprint[SAVE_TRACK_COUNT];
    SaveEliminationRecord elimination[SAVE_TRACK_COUNT];
    SaveDriftRecord drift[SAVE_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} LegacySaveDataV7;

static uint32_t legacy_save_checksum_v7(const LegacySaveDataV7* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV7, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t legacy_save_checksum_v6(const LegacySaveDataV6* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV6, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t legacy_save_checksum_v5(const LegacySaveDataV5* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV5, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t legacy_save_checksum_v4(const LegacySaveDataV4* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV4, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t legacy_save_checksum_v3(const LegacySaveDataV3* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV3, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t legacy_save_checksum(const LegacySaveDataV2* data)
{
    const unsigned char* bytes = (const unsigned char*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < offsetof(LegacySaveDataV2, checksum); i++)
    {
        crc ^= bytes[i];
        for (unsigned bit = 0u; bit < 8u; bit++)
        {
            const uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void remove_save_files(void)
{
    (void)remove(SAVE_DATA_PATH);
    (void)remove(SAVE_TEMP_PATH);
}

int main(void)
{
    remove_save_files();
    assert(save_init());
    const SaveData* data = save_get_data();
    assert(data != NULL);
    assert(save_is_vehicle_unlocked(0u));
    assert(save_is_paint_unlocked(0u, 0u));
    assert(save_is_paint_unlocked(0u, 5u));
    assert(!save_is_paint_unlocked(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(!save_is_paint_unlocked(0u, SAVE_PAINT_DRIFT_CYAN));
    assert(data->single[0].best_finish_ms == 0u);

    assert(save_record_single(0u, 120000u, 39000u, 2u));
    assert(save_record_single(0u, 130000u, 41000u, 3u));
    assert(!save_record_single(SAVE_TRACK_COUNT, 100000u, 30000u, 1u));
    assert(!save_record_single(0u, 100000u, 30000u, 9u));
    assert(!save_record_time_trial(0u, 0u, 500u, 400u));
    assert(!save_record_championship(51u, false));
    assert(save_record_time_trial(1u, 0u, 35000u, 109000u));
    assert(save_record_championship(32u, true));
    assert(save_record_championship(50u, false));
    assert(save_record_endless(2u, 15000u, 240000u));
    assert(save_record_sprint(4u, 85000u, 1u));
    assert(!save_record_sprint(SAVE_TRACK_COUNT, 85000u, 1u));
    assert(save_record_elimination(4u, 110000u, 1u, true));
    assert(!save_record_sprint(4u, 85000u, 9u));
    assert(save_unlock_vehicle(2u));
    assert(save_unlock_paint(1u, 4u));
    assert(save_unlock_paint(2u, 5u));
    assert(save_set_selection(2u, 5u));
    assert(!save_set_selection(SAVE_VEHICLE_COUNT, 0u));
    data = save_get_data();
    assert(data->single[0].best_finish_ms == 120000u);
    assert(data->single[0].best_lap_ms == 39000u);
    assert(data->single[0].best_position == 2u);
    assert(data->time_trial[1][0].best_lap_ms == 35000u);
    assert(data->championship.best_points == 50u);
    assert(data->championship.championships_won == 1u);
    assert(data->endless[2].best_distance_m == 15000u);
    assert(data->sprint[4].best_finish_ms == 85000u);
    assert(data->sprint[4].best_position == 1u);
    assert(data->sprint[4].wins == 1u);
    assert(save_is_vehicle_unlocked(2u));
    assert(save_is_paint_unlocked(1u, 4u));
    assert(save_is_paint_unlocked(2u, 5u));
    assert(data->selected_vehicle == 2u);
    assert(data->selected_paint[2] == 5u);
    assert(save_validate(data));
    SaveData invalid = *data;
    invalid.selected_vehicle = SAVE_VEHICLE_COUNT;
    invalid.checksum = save_checksum(&invalid);
    assert(!save_validate(&invalid));

    save_exit();
    assert(save_init());
    data = save_get_data();
    assert(data->single[0].best_finish_ms == 120000u);
    assert(data->championship.championships_won == 1u);
    assert(data->endless[2].best_distance_m == 15000u);
    assert(data->sprint[4].best_finish_ms == 85000u);
    assert(data->sprint[4].wins == 1u);
    assert(data->selected_vehicle == 2u);
    assert(data->selected_paint[2] == 5u);

    LegacySaveDataV6 legacy_v6;
    memset(&legacy_v6, 0, sizeof(legacy_v6));
    legacy_v6.magic = 0x41524352u;
    legacy_v6.version = 6u;
    memcpy(legacy_v6.single, data->single, sizeof(legacy_v6.single));
    memcpy(legacy_v6.time_trial, data->time_trial,
           sizeof(legacy_v6.time_trial));
    legacy_v6.championship = data->championship;
    memcpy(legacy_v6.endless, data->endless, sizeof(legacy_v6.endless));
    memcpy(legacy_v6.sprint, data->sprint, sizeof(legacy_v6.sprint));
    memcpy(legacy_v6.elimination, data->elimination,
           sizeof(legacy_v6.elimination));
    legacy_v6.unlocked_vehicle_mask = data->unlocked_vehicle_mask;
    memcpy(legacy_v6.unlocked_paint_mask, data->unlocked_paint_mask,
           sizeof(legacy_v6.unlocked_paint_mask));
    legacy_v6.selected_vehicle = data->selected_vehicle;
    memcpy(legacy_v6.selected_paint, data->selected_paint,
           sizeof(legacy_v6.selected_paint));
    legacy_v6.checksum = legacy_save_checksum_v6(&legacy_v6);
    save_exit();

    FILE* v6_file = fopen(SAVE_DATA_PATH, "wb");
    assert(v6_file != NULL);
    assert(fwrite(&legacy_v6, sizeof(legacy_v6), 1u, v6_file) == 1u);
    assert(fclose(v6_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->elimination[4].best_position == 1u);
    assert(data->drift[4].best_score == 0u);
    assert(save_record_drift(4u, 12500u, 4u));
    assert(data->drift[4].best_score == 12500u);
    assert(data->drift[4].best_combo == 4u);
    assert(data->drift[4].runs == 1u);
    assert(!save_record_drift(4u, 100u, 6u));
    save_exit();
    assert(save_init());
    data = save_get_data();
    assert(data->drift[4].best_score == 12500u);
    assert(data->drift[4].best_combo == 4u);
    assert(data->drift[4].runs == 1u);

    LegacySaveDataV7 legacy_v7;
    memset(&legacy_v7, 0, sizeof(legacy_v7));
    legacy_v7.magic = 0x41524352u;
    legacy_v7.version = 7u;
    memcpy(legacy_v7.single, data->single, sizeof(legacy_v7.single));
    memcpy(legacy_v7.time_trial, data->time_trial,
           sizeof(legacy_v7.time_trial));
    legacy_v7.championship = data->championship;
    memcpy(legacy_v7.endless, data->endless, sizeof(legacy_v7.endless));
    memcpy(legacy_v7.sprint, data->sprint, sizeof(legacy_v7.sprint));
    memcpy(legacy_v7.elimination, data->elimination,
           sizeof(legacy_v7.elimination));
    memcpy(legacy_v7.drift, data->drift, sizeof(legacy_v7.drift));
    legacy_v7.unlocked_vehicle_mask = data->unlocked_vehicle_mask;
    for (unsigned vehicle = 0u; vehicle < SAVE_VEHICLE_COUNT; vehicle++)
        legacy_v7.unlocked_paint_mask[vehicle] =
            (1u << SAVE_PAINT_STARTER_COUNT) - 1u;
    legacy_v7.selected_vehicle = data->selected_vehicle;
    memcpy(legacy_v7.selected_paint, data->selected_paint,
           sizeof(legacy_v7.selected_paint));
    legacy_v7.checksum = legacy_save_checksum_v7(&legacy_v7);
    save_exit();

    FILE* v7_file = fopen(SAVE_DATA_PATH, "wb");
    assert(v7_file != NULL);
    assert(fwrite(&legacy_v7, sizeof(legacy_v7), 1u, v7_file) == 1u);
    assert(fclose(v7_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->drift[4].best_score == 12500u);
    assert(data->drift[4].best_combo == 4u);
    assert(!save_is_paint_unlocked(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(!save_is_paint_unlocked(3u, SAVE_PAINT_DRIFT_CYAN));

    LegacySaveDataV5 legacy_v5;
    memset(&legacy_v5, 0, sizeof(legacy_v5));
    legacy_v5.magic = 0x41524352u;
    legacy_v5.version = 5u;
    memcpy(legacy_v5.single, data->single, sizeof(legacy_v5.single));
    memcpy(legacy_v5.time_trial, data->time_trial,
           sizeof(legacy_v5.time_trial));
    legacy_v5.championship = data->championship;
    memcpy(legacy_v5.endless, data->endless, sizeof(legacy_v5.endless));
    memcpy(legacy_v5.sprint, data->sprint, sizeof(legacy_v5.sprint));
    legacy_v5.unlocked_vehicle_mask = data->unlocked_vehicle_mask;
    memcpy(legacy_v5.unlocked_paint_mask, data->unlocked_paint_mask,
           sizeof(legacy_v5.unlocked_paint_mask));
    legacy_v5.selected_vehicle = data->selected_vehicle;
    memcpy(legacy_v5.selected_paint, data->selected_paint,
           sizeof(legacy_v5.selected_paint));
    legacy_v5.checksum = legacy_save_checksum_v5(&legacy_v5);
    save_exit();

    FILE* v5_file = fopen(SAVE_DATA_PATH, "wb");
    assert(v5_file != NULL);
    assert(fwrite(&legacy_v5, sizeof(legacy_v5), 1u, v5_file) == 1u);
    assert(fclose(v5_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->sprint[4].best_finish_ms == 85000u);
    assert(data->elimination[4].best_position == 0u);
    assert(save_record_elimination(4u, 110000u, 1u, true));
    assert(data->elimination[4].best_position == 1u);
    assert(data->elimination[4].best_finish_ms == 110000u);
    assert(data->elimination[4].wins == 1u);
    assert(!save_record_elimination(4u, 100000u, 2u, true));
    assert(!save_record_elimination(4u, 100000u, 9u, false));

    LegacySaveDataV4 legacy_v4;
    memset(&legacy_v4, 0, sizeof(legacy_v4));
    legacy_v4.magic = 0x41524352u;
    legacy_v4.version = 4u;
    memcpy(legacy_v4.single, data->single, sizeof(legacy_v4.single));
    memcpy(legacy_v4.time_trial, data->time_trial,
           sizeof(legacy_v4.time_trial));
    legacy_v4.championship = data->championship;
    memcpy(legacy_v4.endless, data->endless, sizeof(legacy_v4.endless));
    legacy_v4.unlocked_vehicle_mask = data->unlocked_vehicle_mask;
    memcpy(legacy_v4.unlocked_paint_mask, data->unlocked_paint_mask,
           sizeof(legacy_v4.unlocked_paint_mask));
    legacy_v4.selected_vehicle = data->selected_vehicle;
    memcpy(legacy_v4.selected_paint, data->selected_paint,
           sizeof(legacy_v4.selected_paint));
    legacy_v4.checksum = legacy_save_checksum_v4(&legacy_v4);
    save_exit();

    FILE* v4_file = fopen(SAVE_DATA_PATH, "wb");
    assert(v4_file != NULL);
    assert(fwrite(&legacy_v4, sizeof(legacy_v4), 1u, v4_file) == 1u);
    assert(fclose(v4_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->single[0].best_finish_ms == 120000u);
    assert(data->sprint[4].best_finish_ms == 0u);
    assert(save_record_sprint(4u, 90000u, 1u));

    LegacySaveDataV3 legacy_v3;
    memset(&legacy_v3, 0, sizeof(legacy_v3));
    legacy_v3.magic = 0x41524352u;
    legacy_v3.version = 3u;
    memcpy(legacy_v3.single, data->single, sizeof(legacy_v3.single));
    for (unsigned track = 0u; track < LEGACY_TRACK_COUNT; track++)
        memcpy(legacy_v3.time_trial[track], data->time_trial[track],
               sizeof(legacy_v3.time_trial[track]));
    legacy_v3.championship = data->championship;
    legacy_v3.championship.best_points = 32u;
    memcpy(legacy_v3.endless, data->endless, sizeof(legacy_v3.endless));
    legacy_v3.unlocked_vehicle_mask = data->unlocked_vehicle_mask;
    memcpy(legacy_v3.unlocked_paint_mask, data->unlocked_paint_mask,
           sizeof(legacy_v3.unlocked_paint_mask));
    legacy_v3.selected_vehicle = data->selected_vehicle;
    memcpy(legacy_v3.selected_paint, data->selected_paint,
           sizeof(legacy_v3.selected_paint));
    legacy_v3.checksum = legacy_save_checksum_v3(&legacy_v3);
    save_exit();

    FILE* v3_file = fopen(SAVE_DATA_PATH, "wb");
    assert(v3_file != NULL);
    assert(fwrite(&legacy_v3, sizeof(legacy_v3), 1u, v3_file) == 1u);
    assert(fclose(v3_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->single[0].best_finish_ms == 120000u);
    assert(data->time_trial[1][0].best_lap_ms == 35000u);
    assert(data->endless[2].best_distance_m == 15000u);
    assert(data->single[4].best_finish_ms == 0u);
    assert(save_record_single(4u, 118000u, 38000u, 1u));
    assert(save_get_data()->single[4].best_finish_ms == 118000u);

    LegacySaveDataV2 legacy;
    memset(&legacy, 0, sizeof(legacy));
    legacy.magic = 0x41524352u;
    legacy.version = 2u;
    memcpy(legacy.single, data->single, sizeof(legacy.single));
    for (unsigned track = 0u; track < LEGACY_TRACK_COUNT; track++)
        memcpy(legacy.time_trial[track], data->time_trial[track],
               sizeof(legacy.time_trial[track]));
    legacy.championship = data->championship;
    legacy.championship.best_points = 32u;
    memcpy(legacy.endless, data->endless, sizeof(legacy.endless));
    legacy.unlocked_vehicle_mask = 0x07u;
    for (unsigned i = 0u; i < 3u; i++)
        legacy.unlocked_paint_mask[i] = 0x1Fu;
    legacy.selected_vehicle = 2u;
    legacy.selected_paint[0] = 0u;
    legacy.selected_paint[1] = 0u;
    legacy.selected_paint[2] = 4u;
    legacy.checksum = legacy_save_checksum(&legacy);
    save_exit();

    FILE* legacy_file = fopen(SAVE_DATA_PATH, "wb");
    assert(legacy_file != NULL);
    assert(fwrite(&legacy, sizeof(legacy), 1u, legacy_file) == 1u);
    assert(fclose(legacy_file) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data->version == 8u);
    assert(data->selected_vehicle == 2u);
    assert(data->selected_paint[2] == 4u);
    assert(save_is_vehicle_unlocked(3u));
    assert(save_is_paint_unlocked(0u, 5u));
    assert(save_is_paint_unlocked(2u, 5u));
    assert(save_is_paint_unlocked(3u, 5u));
    assert(!save_is_paint_unlocked(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(!save_is_paint_unlocked(0u, SAVE_PAINT_DRIFT_CYAN));
    assert(save_unlock_paint_all(SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(save_is_paint_unlocked(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(save_is_paint_unlocked(3u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(save_unlock_paint_all(SAVE_PAINT_DRIFT_CYAN));
    assert(save_is_paint_unlocked(0u, SAVE_PAINT_DRIFT_CYAN));
    assert(save_is_paint_unlocked(3u, SAVE_PAINT_DRIFT_CYAN));
    assert(data->single[0].best_finish_ms == 120000u);
    assert(data->championship.championships_won == 1u);
    assert(save_set_selection(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD));
    assert(save_set_selection(3u, SAVE_PAINT_DRIFT_CYAN));
    save_exit();

    assert(save_init());
    data = save_get_data();
    assert(data->selected_vehicle == 3u);
    assert(data->selected_paint[0] == SAVE_PAINT_CHAMPIONSHIP_GOLD);
    assert(data->selected_paint[3] == SAVE_PAINT_DRIFT_CYAN);
    assert(save_is_paint_unlocked(3u, SAVE_PAINT_DRIFT_CYAN));
    save_exit();

    FILE* corrupt = fopen(SAVE_DATA_PATH, "wb");
    assert(corrupt != NULL);
    assert(fwrite("bad", 1u, 3u, corrupt) == 3u);
    assert(fclose(corrupt) == 0);
    assert(save_init());
    data = save_get_data();
    assert(data != NULL);
    assert(data->single[0].best_finish_ms == 0u);
    assert(save_is_vehicle_unlocked(0u));
    save_exit();

    remove_save_files();
    puts("Save-data tests passed.");
    return 0;
}
