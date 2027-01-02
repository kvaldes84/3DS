#include "save.h"

#include <stdio.h>
#include <string.h>
#include <stddef.h>

#define SAVE_MAGIC 0x41524352u /* ARCR */
#define SAVE_VERSION 8u
#define SAVE_LEGACY_VERSION_V7 7u
#define SAVE_LEGACY_VERSION_V6 6u
#define SAVE_LEGACY_VERSION_V5 5u
#define SAVE_LEGACY_VERSION_V4 4u
#define SAVE_LEGACY_VERSION_V3 3u
#define SAVE_LEGACY_VERSION_V2 2u
#define SAVE_LEGACY_TRACK_COUNT 4u
#define SAVE_LEGACY_VEHICLE_COUNT 3u
#define SAVE_LEGACY_PAINT_COUNT 6u
#define SAVE_ALL_VEHICLES ((1u << SAVE_VEHICLE_COUNT) - 1u)
#define SAVE_ALL_PAINTS ((1u << SAVE_PAINT_COUNT) - 1u)
#define SAVE_ALL_LEGACY_PAINTS ((1u << SAVE_LEGACY_PAINT_COUNT) - 1u)
#define SAVE_STARTER_PAINT_MASK SAVE_ALL_LEGACY_PAINTS

static SaveData save_data;
static bool save_initialized;
static bool save_dirty;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_LEGACY_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_LEGACY_TRACK_COUNT][SAVE_LEGACY_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_LEGACY_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_LEGACY_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_LEGACY_VEHICLE_COUNT];
    uint32_t checksum;
} SaveDataV2;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    SaveSingleRecord single[SAVE_LEGACY_TRACK_COUNT];
    SaveTimeTrialRecord time_trial[SAVE_LEGACY_TRACK_COUNT][SAVE_VEHICLE_COUNT];
    SaveChampionshipRecord championship;
    SaveEndlessRecord endless[SAVE_LEGACY_TRACK_COUNT];
    uint32_t unlocked_vehicle_mask;
    uint32_t unlocked_paint_mask[SAVE_VEHICLE_COUNT];
    uint32_t selected_vehicle;
    uint32_t selected_paint[SAVE_VEHICLE_COUNT];
    uint32_t checksum;
} SaveDataV3;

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
} SaveDataV4;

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
} SaveDataV5;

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
} SaveDataV6;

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
} SaveDataV7;

static uint32_t save_checksum_bytes(const void* data, size_t count)
{
    if (data == NULL)
        return 0u;
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < count; i++)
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

static uint32_t save_checksum_v2(const SaveDataV2* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV2, checksum));
}

static uint32_t save_checksum_v3(const SaveDataV3* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV3, checksum));
}

static uint32_t save_checksum_v4(const SaveDataV4* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV4, checksum));
}

static uint32_t save_checksum_v5(const SaveDataV5* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV5, checksum));
}

static uint32_t save_checksum_v6(const SaveDataV6* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV6, checksum));
}

static uint32_t save_checksum_v7(const SaveDataV7* data)
{
    return data == NULL ? 0u :
        save_checksum_bytes(data, offsetof(SaveDataV7, checksum));
}

static bool save_validate_v2(const SaveDataV2* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V2 ||
        data->checksum != save_checksum_v2(data) ||
        data->selected_vehicle >= SAVE_LEGACY_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask & (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask &
         ~((1u << SAVE_LEGACY_VEHICLE_COUNT) - 1u)) != 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_LEGACY_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_LEGACY_TRACK_COUNT; i++)
        if (data->single[i].best_position > 8u)
            return false;
    return data->championship.best_points <= 40u;
}

static bool save_validate_v6(const SaveDataV6* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V6 ||
        data->checksum != save_checksum_v6(data) ||
        data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask & (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
    {
        if (data->single[i].best_position > 8u ||
            data->sprint[i].best_position > 8u ||
            (data->sprint[i].best_finish_ms == 0u &&
             (data->sprint[i].best_position != 0u ||
              data->sprint[i].wins != 0u)) ||
            data->elimination[i].best_position > 8u ||
            (data->elimination[i].wins > 0u &&
             data->elimination[i].best_finish_ms == 0u) ||
            (data->elimination[i].best_finish_ms > 0u &&
             data->elimination[i].best_position == 0u))
            return false;
    }
    return data->championship.best_points <= 50u;
}

static bool save_validate_v5(const SaveDataV5* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V5 ||
        data->checksum != save_checksum_v5(data) ||
        data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask & (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
    {
        if (data->single[i].best_position > 8u ||
            data->sprint[i].best_position > 8u ||
            (data->sprint[i].best_finish_ms == 0u &&
             (data->sprint[i].best_position != 0u ||
              data->sprint[i].wins != 0u)))
            return false;
    }
    return data->championship.best_points <= 50u;
}

static bool save_validate_v4(const SaveDataV4* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V4 ||
        data->checksum != save_checksum_v4(data) ||
        data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask & (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
        if (data->single[i].best_position > 8u)
            return false;
    return data->championship.best_points <= 50u;
}

static bool save_validate_v3(const SaveDataV3* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V3 ||
        data->checksum != save_checksum_v3(data) ||
        data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask & (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_LEGACY_TRACK_COUNT; i++)
        if (data->single[i].best_position > 8u)
            return false;
    return data->championship.best_points <= 40u;
}

static bool save_validate_v7(const SaveDataV7* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_LEGACY_VERSION_V7 ||
        data->checksum != save_checksum_v7(data) ||
        data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask &
         (1u << data->selected_vehicle)) == 0u ||
        (data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;

    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_LEGACY_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_LEGACY_PAINT_COUNT ||
            (data->unlocked_paint_mask[i] &
             (1u << data->selected_paint[i])) == 0u)
            return false;
    }
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
    {
        if (data->single[i].best_position > 8u ||
            data->sprint[i].best_position > 8u ||
            (data->sprint[i].best_finish_ms == 0u &&
             (data->sprint[i].best_position != 0u ||
              data->sprint[i].wins != 0u)) ||
            data->elimination[i].best_position > 8u ||
            (data->elimination[i].wins > 0u &&
             data->elimination[i].best_finish_ms == 0u) ||
            (data->elimination[i].best_finish_ms > 0u &&
             data->elimination[i].best_position == 0u) ||
            data->drift[i].best_combo > 5u)
            return false;
    }
    return data->championship.best_points <= 50u;
}

static void save_migrate_v7(const SaveDataV7* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    memcpy(save_data.time_trial, legacy->time_trial, sizeof(legacy->time_trial));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    memcpy(save_data.sprint, legacy->sprint, sizeof(legacy->sprint));
    memcpy(save_data.elimination, legacy->elimination,
           sizeof(legacy->elimination));
    memcpy(save_data.drift, legacy->drift, sizeof(legacy->drift));
    save_data.unlocked_vehicle_mask = legacy->unlocked_vehicle_mask;
    memcpy(save_data.unlocked_paint_mask, legacy->unlocked_paint_mask,
           sizeof(legacy->unlocked_paint_mask));
    save_data.selected_vehicle = legacy->selected_vehicle;
    memcpy(save_data.selected_paint, legacy->selected_paint,
           sizeof(legacy->selected_paint));
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_migrate_v6(const SaveDataV6* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    memcpy(save_data.time_trial, legacy->time_trial, sizeof(legacy->time_trial));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    memcpy(save_data.sprint, legacy->sprint, sizeof(legacy->sprint));
    memcpy(save_data.elimination, legacy->elimination,
           sizeof(legacy->elimination));
    save_data.unlocked_vehicle_mask = legacy->unlocked_vehicle_mask;
    memcpy(save_data.unlocked_paint_mask, legacy->unlocked_paint_mask,
           sizeof(legacy->unlocked_paint_mask));
    save_data.selected_vehicle = legacy->selected_vehicle;
    memcpy(save_data.selected_paint, legacy->selected_paint,
           sizeof(legacy->selected_paint));
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_migrate_v5(const SaveDataV5* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    memcpy(save_data.time_trial, legacy->time_trial, sizeof(legacy->time_trial));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    memcpy(save_data.sprint, legacy->sprint, sizeof(legacy->sprint));
    save_data.unlocked_vehicle_mask = legacy->unlocked_vehicle_mask;
    memcpy(save_data.unlocked_paint_mask, legacy->unlocked_paint_mask,
           sizeof(legacy->unlocked_paint_mask));
    save_data.selected_vehicle = legacy->selected_vehicle;
    memcpy(save_data.selected_paint, legacy->selected_paint,
           sizeof(legacy->selected_paint));
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_migrate_v4(const SaveDataV4* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    memcpy(save_data.time_trial, legacy->time_trial, sizeof(legacy->time_trial));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    save_data.unlocked_vehicle_mask = legacy->unlocked_vehicle_mask;
    memcpy(save_data.unlocked_paint_mask, legacy->unlocked_paint_mask,
           sizeof(legacy->unlocked_paint_mask));
    save_data.selected_vehicle = legacy->selected_vehicle;
    memcpy(save_data.selected_paint, legacy->selected_paint,
           sizeof(legacy->selected_paint));
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_migrate_v3(const SaveDataV3* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    for (unsigned track = 0u; track < SAVE_LEGACY_TRACK_COUNT; track++)
        memcpy(save_data.time_trial[track], legacy->time_trial[track],
               sizeof(legacy->time_trial[track]));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    save_data.unlocked_vehicle_mask = legacy->unlocked_vehicle_mask;
    memcpy(save_data.unlocked_paint_mask, legacy->unlocked_paint_mask,
           sizeof(legacy->unlocked_paint_mask));
    save_data.selected_vehicle = legacy->selected_vehicle;
    memcpy(save_data.selected_paint, legacy->selected_paint,
           sizeof(legacy->selected_paint));
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_migrate_v2(const SaveDataV2* legacy)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    memcpy(save_data.single, legacy->single, sizeof(legacy->single));
    for (unsigned track = 0u; track < SAVE_LEGACY_TRACK_COUNT; track++)
        memcpy(save_data.time_trial[track], legacy->time_trial[track],
               sizeof(legacy->time_trial[track]));
    save_data.championship = legacy->championship;
    memcpy(save_data.endless, legacy->endless, sizeof(legacy->endless));
    save_data.unlocked_vehicle_mask =
        legacy->unlocked_vehicle_mask | (1u << (SAVE_VEHICLE_COUNT - 1u));
    for (unsigned i = 0u; i < SAVE_LEGACY_VEHICLE_COUNT; i++)
    {
        save_data.unlocked_paint_mask[i] =
            legacy->unlocked_paint_mask[i] | (1u << (SAVE_LEGACY_PAINT_COUNT - 1u));
        save_data.selected_paint[i] = legacy->selected_paint[i];
    }
    save_data.unlocked_paint_mask[SAVE_VEHICLE_COUNT - 1u] = SAVE_STARTER_PAINT_MASK;
    save_data.selected_paint[SAVE_VEHICLE_COUNT - 1u] = 0u;
    save_data.selected_vehicle = legacy->selected_vehicle;
    save_data.checksum = save_checksum(&save_data);
    save_dirty = true;
}

static void save_defaults(void)
{
    memset(&save_data, 0, sizeof(save_data));
    save_data.magic = SAVE_MAGIC;
    save_data.version = SAVE_VERSION;
    save_data.unlocked_vehicle_mask = SAVE_ALL_VEHICLES;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        save_data.unlocked_paint_mask[i] = SAVE_STARTER_PAINT_MASK;
        save_data.selected_paint[i] = 0u;
    }
    save_data.selected_vehicle = 0u;
    save_data.checksum = save_checksum(&save_data);
}

uint32_t save_checksum(const SaveData* data)
{
    if (data == NULL)
        return 0u;

    const uint8_t* bytes = (const uint8_t*)data;
    const size_t count = offsetof(SaveData, checksum);
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < count; i++)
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

bool save_validate(const SaveData* data)
{
    if (data == NULL || data->magic != SAVE_MAGIC ||
        data->version != SAVE_VERSION ||
        data->checksum != save_checksum(data))
        return false;

    if ((data->unlocked_vehicle_mask & ~SAVE_ALL_VEHICLES) != 0u)
        return false;
    if (data->selected_vehicle >= SAVE_VEHICLE_COUNT ||
        (data->unlocked_vehicle_mask &
         (1u << data->selected_vehicle)) == 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_VEHICLE_COUNT; i++)
    {
        if ((data->unlocked_paint_mask[i] & ~SAVE_ALL_PAINTS) != 0u ||
            data->selected_paint[i] >= SAVE_PAINT_COUNT)
            return false;
    }
    if ((data->unlocked_paint_mask[data->selected_vehicle] &
         (1u << data->selected_paint[data->selected_vehicle])) == 0u)
        return false;
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
    {
        if (data->single[i].best_position > 8u)
            return false;
    }
    if (data->championship.best_points > 50u)
        return false;
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
    {
        if (data->sprint[i].best_position > 8u ||
            (data->sprint[i].best_finish_ms == 0u &&
             (data->sprint[i].best_position != 0u ||
              data->sprint[i].wins != 0u)) ||
            data->elimination[i].best_position > 8u ||
            (data->elimination[i].wins > 0u &&
             data->elimination[i].best_finish_ms == 0u) ||
            (data->elimination[i].best_finish_ms > 0u &&
             data->elimination[i].best_position == 0u))
            return false;
    }
    for (unsigned i = 0u; i < SAVE_TRACK_COUNT; i++)
        if (data->drift[i].best_combo > 5u)
            return false;
    return true;
}

bool save_init(void)
{
    save_defaults();
    save_initialized = true;
    save_dirty = false;

    FILE* file = fopen(SAVE_DATA_PATH, "rb");
    if (file == NULL)
        return true;

    uint32_t header[2] = {0u, 0u};
    const size_t header_count = fread(header, sizeof(header), 1u, file);
    if (header_count != 1u || fseek(file, 0L, SEEK_SET) != 0)
    {
        (void)fclose(file);
        return true;
    }

    if (header[1] == SAVE_VERSION)
    {
        SaveData candidate;
        const size_t read_count = fread(&candidate, sizeof(candidate), 1u,
                                        file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate(&candidate))
            save_data = candidate;
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V7)
    {
        SaveDataV7 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v7(&legacy))
        {
            save_migrate_v7(&legacy);
            (void)save_flush();
        }
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V6)
    {
        SaveDataV6 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v6(&legacy))
        {
            save_migrate_v6(&legacy);
            (void)save_flush();
        }
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V5)
    {
        SaveDataV5 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v5(&legacy))
        {
            save_migrate_v5(&legacy);
            (void)save_flush();
        }
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V4)
    {
        SaveDataV4 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v4(&legacy))
        {
            save_migrate_v4(&legacy);
            (void)save_flush();
        }
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V3)
    {
        SaveDataV3 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v3(&legacy))
        {
            save_migrate_v3(&legacy);
            (void)save_flush();
        }
        return true;
    }

    if (header[1] == SAVE_LEGACY_VERSION_V2)
    {
        SaveDataV2 legacy;
        const size_t read_count = fread(&legacy, sizeof(legacy), 1u, file);
        const int trailing = fgetc(file);
        const bool read_error = ferror(file) != 0;
        const int close_result = fclose(file);
        if (read_count == 1u && trailing == EOF && !read_error &&
            close_result == 0 && save_validate_v2(&legacy))
        {
            save_migrate_v2(&legacy);
            (void)save_flush();
        }
        return true;
    }

    (void)fclose(file);
    return true;
}

bool save_flush(void)
{
    if (!save_initialized)
        return false;

    SaveData candidate = save_data;
    candidate.magic = SAVE_MAGIC;
    candidate.version = SAVE_VERSION;
    candidate.checksum = save_checksum(&candidate);

    FILE* file = fopen(SAVE_TEMP_PATH, "wb");
    if (file == NULL)
        return false;

    const size_t written = fwrite(&candidate, sizeof(candidate), 1u, file);
    const int flush_result = fflush(file);
    const int close_result = fclose(file);
    if (written != 1u || flush_result != 0 || close_result != 0)
    {
        (void)remove(SAVE_TEMP_PATH);
        return false;
    }

    if (rename(SAVE_TEMP_PATH, SAVE_DATA_PATH) != 0)
    {
        (void)remove(SAVE_TEMP_PATH);
        return false;
    }

    save_data = candidate;
    save_dirty = false;
    return true;
}

void save_reset(void)
{
    save_defaults();
    save_initialized = true;
    save_dirty = true;
}

const SaveData* save_get_data(void)
{
    return save_initialized ? &save_data : NULL;
}

bool save_record_single(unsigned track, uint32_t finish_ms,
                        uint32_t best_lap_ms, unsigned position)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT ||
        finish_ms == 0u || position == 0u || position > 8u)
        return false;

    SaveSingleRecord* record = &save_data.single[track];
    bool changed = false;
    if (record->best_finish_ms == 0u || finish_ms < record->best_finish_ms)
    {
        record->best_finish_ms = finish_ms;
        changed = true;
    }
    if (best_lap_ms > 0u &&
        (record->best_lap_ms == 0u || best_lap_ms < record->best_lap_ms))
    {
        record->best_lap_ms = best_lap_ms;
        changed = true;
    }
    if (record->best_position == 0u || position < record->best_position)
    {
        record->best_position = position;
        changed = true;
    }
    if (position == 1u)
    {
        record->wins++;
        changed = true;
    }
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_record_time_trial(unsigned track, unsigned vehicle,
                            uint32_t best_lap_ms, uint32_t total_ms)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT ||
        vehicle >= SAVE_VEHICLE_COUNT || best_lap_ms == 0u ||
        total_ms == 0u || best_lap_ms > total_ms)
        return false;

    SaveTimeTrialRecord* record = &save_data.time_trial[track][vehicle];
    bool changed = false;
    if (record->best_lap_ms == 0u || best_lap_ms < record->best_lap_ms)
    {
        record->best_lap_ms = best_lap_ms;
        changed = true;
    }
    if (record->best_total_ms == 0u || total_ms < record->best_total_ms)
    {
        record->best_total_ms = total_ms;
        changed = true;
    }
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_record_championship(uint32_t points, bool won)
{
    if (!save_initialized || points == 0u || points > 50u)
        return false;

    bool changed = false;
    if (points > save_data.championship.best_points)
    {
        save_data.championship.best_points = points;
        changed = true;
    }
    if (won)
    {
        save_data.championship.championships_won++;
        changed = true;
    }
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_record_endless(unsigned track, uint32_t distance_m,
                         uint32_t elapsed_ms)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT ||
        distance_m == 0u || elapsed_ms == 0u)
        return false;

    SaveEndlessRecord* record = &save_data.endless[track];
    if (distance_m <= record->best_distance_m)
        return true;

    record->best_distance_m = distance_m;
    record->best_elapsed_ms = elapsed_ms;
    save_dirty = true;
    return save_flush();
}

bool save_record_sprint(unsigned track, uint32_t finish_ms,
                        unsigned position)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT ||
        finish_ms == 0u || position == 0u || position > 8u)
        return false;

    SaveSprintRecord* record = &save_data.sprint[track];
    bool changed = false;
    if (record->best_finish_ms == 0u || finish_ms < record->best_finish_ms)
    {
        record->best_finish_ms = finish_ms;
        changed = true;
    }
    if (record->best_position == 0u || position < record->best_position)
    {
        record->best_position = position;
        changed = true;
    }
    if (position == 1u)
    {
        record->wins++;
        changed = true;
    }
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_record_elimination(unsigned track, uint32_t finish_ms,
                             unsigned position, bool won)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT ||
        finish_ms == 0u || position == 0u || position > 8u ||
        (won && position != 1u))
        return false;

    SaveEliminationRecord* record = &save_data.elimination[track];
    bool changed = false;
    if (record->best_position == 0u || position < record->best_position)
    {
        record->best_position = position;
        changed = true;
    }
    if (won)
    {
        if (record->best_finish_ms == 0u ||
            finish_ms < record->best_finish_ms)
        {
            record->best_finish_ms = finish_ms;
            changed = true;
        }
        record->wins++;
        changed = true;
    }
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_record_drift(unsigned track, uint32_t score,
                        unsigned best_combo)
{
    if (!save_initialized || track >= SAVE_TRACK_COUNT || best_combo > 5u)
        return false;

    SaveDriftRecord* record = &save_data.drift[track];
    bool changed = false;
    if (score > record->best_score)
    {
        record->best_score = score;
        changed = true;
    }
    if (best_combo > record->best_combo)
    {
        record->best_combo = best_combo;
        changed = true;
    }
    record->runs++;
    changed = true;
    if (changed)
    {
        save_dirty = true;
        return save_flush();
    }
    return true;
}

bool save_is_vehicle_unlocked(unsigned vehicle)
{
    return save_initialized && vehicle < SAVE_VEHICLE_COUNT &&
        (save_data.unlocked_vehicle_mask & (1u << vehicle)) != 0u;
}

bool save_unlock_vehicle(unsigned vehicle)
{
    if (!save_initialized || vehicle >= SAVE_VEHICLE_COUNT)
        return false;
    const uint32_t mask = 1u << vehicle;
    if ((save_data.unlocked_vehicle_mask & mask) != 0u)
        return true;
    save_data.unlocked_vehicle_mask |= mask;
    save_dirty = true;
    return save_flush();
}

bool save_is_paint_unlocked(unsigned vehicle, unsigned paint)
{
    return save_initialized && vehicle < SAVE_VEHICLE_COUNT &&
        paint < SAVE_PAINT_COUNT &&
        (save_data.unlocked_paint_mask[vehicle] & (1u << paint)) != 0u;
}

bool save_unlock_paint(unsigned vehicle, unsigned paint)
{
    if (!save_initialized || vehicle >= SAVE_VEHICLE_COUNT ||
        paint >= SAVE_PAINT_COUNT)
        return false;
    const uint32_t mask = 1u << paint;
    if ((save_data.unlocked_paint_mask[vehicle] & mask) != 0u)
        return true;
    save_data.unlocked_paint_mask[vehicle] |= mask;
    save_dirty = true;
    return save_flush();
}

bool save_unlock_paint_all(unsigned paint)
{
    if (!save_initialized || paint >= SAVE_PAINT_COUNT)
        return false;

    const uint32_t mask = 1u << paint;
    bool changed = false;
    for (unsigned vehicle = 0u; vehicle < SAVE_VEHICLE_COUNT; vehicle++)
    {
        if ((save_data.unlocked_paint_mask[vehicle] & mask) == 0u)
        {
            save_data.unlocked_paint_mask[vehicle] |= mask;
            changed = true;
        }
    }

    if (!changed)
        return true;
    save_dirty = true;
    return save_flush();
}

bool save_set_selection(unsigned vehicle, unsigned paint)
{
    if (!save_initialized || vehicle >= SAVE_VEHICLE_COUNT ||
        paint >= SAVE_PAINT_COUNT ||
        !save_is_vehicle_unlocked(vehicle) ||
        !save_is_paint_unlocked(vehicle, paint))
        return false;

    if (save_data.selected_vehicle == vehicle &&
        save_data.selected_paint[vehicle] == paint)
        return true;

    save_data.selected_vehicle = vehicle;
    save_data.selected_paint[vehicle] = paint;
    save_dirty = true;
    return save_flush();
}

void save_exit(void)
{
    if (save_initialized && save_dirty)
        (void)save_flush();
    save_initialized = false;
    save_dirty = false;
}
