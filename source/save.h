#ifndef ARCADRACER_SAVE_H
#define ARCADRACER_SAVE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SAVE_TRACK_COUNT 5u
#define SAVE_VEHICLE_COUNT 4u
#define SAVE_PAINT_COUNT 8u
#define SAVE_PAINT_STARTER_COUNT 6u
#define SAVE_PAINT_CHAMPIONSHIP_GOLD 6u
#define SAVE_PAINT_DRIFT_CYAN 7u

#ifdef SAVE_TEST
#define SAVE_DATA_PATH "/tmp/arcaderacer-save-test.dat"
#define SAVE_TEMP_PATH "/tmp/arcaderacer-save-test.dat.tmp"
#else
#ifndef SAVE_DATA_PATH
#define SAVE_DATA_PATH "sdmc:/3ds/ArcadeRacer/ArcadeRacer.sav"
#endif

#ifndef SAVE_TEMP_PATH
#define SAVE_TEMP_PATH "sdmc:/3ds/ArcadeRacer/ArcadeRacer.sav.tmp"
#endif
#endif

typedef struct
{
    uint32_t best_finish_ms;
    uint32_t best_lap_ms;
    uint32_t best_position;
    uint32_t wins;
} SaveSingleRecord;

typedef struct
{
    uint32_t best_lap_ms;
    uint32_t best_total_ms;
} SaveTimeTrialRecord;

typedef struct
{
    uint32_t best_points;
    uint32_t championships_won;
} SaveChampionshipRecord;

typedef struct
{
    uint32_t best_distance_m;
    uint32_t best_elapsed_ms;
} SaveEndlessRecord;

typedef struct
{
    uint32_t best_finish_ms;
    uint32_t best_position;
    uint32_t wins;
} SaveSprintRecord;

typedef struct
{
    uint32_t best_finish_ms;
    uint32_t best_position;
    uint32_t wins;
} SaveEliminationRecord;

typedef struct
{
    uint32_t best_score;
    uint32_t best_combo;
    uint32_t runs;
} SaveDriftRecord;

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
} SaveData;

bool save_init(void);
void save_exit(void);
bool save_flush(void);
void save_reset(void);
const SaveData* save_get_data(void);
bool save_validate(const SaveData* data);
uint32_t save_checksum(const SaveData* data);

bool save_record_single(unsigned track, uint32_t finish_ms,
                        uint32_t best_lap_ms, unsigned position);
bool save_record_time_trial(unsigned track, unsigned vehicle,
                            uint32_t best_lap_ms, uint32_t total_ms);
bool save_record_championship(uint32_t points, bool won);
bool save_record_endless(unsigned track, uint32_t distance_m,
                         uint32_t elapsed_ms);
bool save_record_sprint(unsigned track, uint32_t finish_ms,
                        unsigned position);
bool save_record_elimination(unsigned track, uint32_t finish_ms,
                             unsigned position, bool won);
bool save_record_drift(unsigned track, uint32_t score, unsigned best_combo);

bool save_is_vehicle_unlocked(unsigned vehicle);
bool save_unlock_vehicle(unsigned vehicle);
bool save_is_paint_unlocked(unsigned vehicle, unsigned paint);
bool save_unlock_paint(unsigned vehicle, unsigned paint);
bool save_unlock_paint_all(unsigned paint);
bool save_set_selection(unsigned vehicle, unsigned paint);

#endif
