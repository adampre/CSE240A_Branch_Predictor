//========================================================//
//  predictor.c                                           //
//  Source file for the Branch Predictor                  //
//                                                        //
//  Implement the various branch predictors below as      //
//  described in the README                               //
//========================================================//
#include <stdio.h>
#include <string.h>
#include "predictor.h"

//
// TODO:Student Information
//
const char *studentName = "Adam Pressler";
const char *studentID   = "200179350";
const char *email       = "apressler@ucsd.edu";

//------------------------------------//
//      Predictor Configuration       //
//------------------------------------//

// Handy Global for use in output routines
const char *bpName[4] = { "Static", "Gshare",
                          "Tournament", "Custom" };

int ghistoryBits; // Number of bits used for Global History
int lhistoryBits; // Number of bits used for Local History
int pcIndexBits;  // Number of bits used for PC index
int bpType;       // Branch Prediction Type
int verbose;

//------------------------------------//
//      Predictor Data Structures     //
//------------------------------------//

static uint32_t global_history;
static uint32_t history_mask;
static uint8_t update_counter(uint8_t counter, uint8_t outcome)
{
    if (outcome == TAKEN && counter < ST)
        return counter + 1;
    if (outcome == NOTTAKEN && counter > SN)
        return counter - 1;
    return counter;
}

static uint8_t *gshare_counters;

static uint8_t *global_prediction;
static uint8_t *chooser;
static uint16_t *local_history;
static uint8_t *local_prediction;

// Four 2-bit counters fit in each byte.
static uint8_t read_counter(const uint8_t *table, uint32_t index)
{
    unsigned shift = (index % 4) * 2;
    return (table[index / 4] >> shift) & 3u;
}

static void train_counter(uint8_t *table, uint32_t index, uint8_t outcome)
{
    unsigned shift = (index % 4) * 2;
    uint8_t next = update_counter(read_counter(table, index), outcome);
    table[index / 4] = (table[index / 4] & ~(3u << shift)) | (next << shift);
}

static uint32_t entry_count(int bits)
{
    if (bits < 0 || bits >= 32) {
        fprintf(stderr, "Predictor bit count must be between 0 and 31.\n");
        exit(EXIT_FAILURE);
    }
    return UINT32_C(1) << bits;
}

static size_t counter_bytes(uint32_t count)
{
    return (count + 3u) / 4u;
}

static void check_budget(uint64_t table_bytes)
{
    const unsigned budget_bytes = (64u * 1024u + 256u) / 8u;
    size_t state_bytes = sizeof global_history + sizeof history_mask +
        sizeof gshare_counters + sizeof global_prediction + sizeof chooser +
        sizeof local_history + sizeof local_prediction;

    if (table_bytes + state_bytes > budget_bytes) {
        fprintf(stderr, "Predictor configuration exceeds the storage budget.\n");
        exit(EXIT_FAILURE);
    }
}

static void *allocate_table(size_t bytes, uint8_t fill)
{
    void *table = malloc(bytes);
    if (table == NULL) {
        fprintf(stderr, "Could not allocate predictor storage.\n");
        exit(EXIT_FAILURE);
    }
    memset(table, fill, bytes);
    return table;
}

// --- init functions ---

void init_gshare()
{
    size_t bytes = counter_bytes(entry_count(ghistoryBits));
    check_budget(bytes);
    gshare_counters = allocate_table(bytes, WN * 0x55u);
}

void init_tournament()
{
    size_t global_bytes = counter_bytes(entry_count(ghistoryBits));
    size_t local_bytes = counter_bytes(entry_count(lhistoryBits));
    uint64_t history_bytes = (uint64_t)entry_count(pcIndexBits) * sizeof *local_history;
    check_budget(2u * global_bytes + local_bytes + history_bytes);

    global_prediction = allocate_table(global_bytes, WN * 0x55u);
    chooser = allocate_table(global_bytes, WT * 0x55u);
    local_history = allocate_table(history_bytes, 0);
    local_prediction = allocate_table(local_bytes, WN * 0x55u);
}

void init_custom()
{

}

void init_predictor()
{
    free(gshare_counters);
    free(global_prediction);
    free(chooser);
    free(local_history);
    free(local_prediction);
    gshare_counters = NULL;
    global_prediction = NULL;
    chooser = NULL;
    local_history = NULL;
    local_prediction = NULL;

    history_mask = entry_count(ghistoryBits) - 1;
    global_history = 0;

    switch (bpType)
    {
        case STATIC:
            break;

        case GSHARE:
            init_gshare();
            break;

        case TOURNAMENT:
            init_tournament();
            break;

        case CUSTOM:
            init_custom();
            break;

        default:
            break;
    }
}

// --- prediction functions ---

uint8_t make_gshare_prediction(uint32_t pc)
{
    return read_counter(gshare_counters, (pc ^ global_history) & history_mask) >= WT ? TAKEN : NOTTAKEN;
}

uint8_t make_tournament_prediction(uint32_t pc)
{
    uint8_t global_guess = read_counter(global_prediction, global_history) >= WT ? TAKEN : NOTTAKEN;
    uint32_t pc_index = pc & ((UINT32_C(1) << pcIndexBits) - 1);
    uint8_t local_guess = read_counter(local_prediction, local_history[pc_index]) >= WT ? TAKEN : NOTTAKEN;

    return read_counter(chooser, global_history) >= WT ? global_guess : local_guess;
}

uint8_t make_custom_prediction(uint32_t pc)
{
    //TODO: Implement custom prediction
    return NOTTAKEN;
}

uint8_t make_prediction(uint32_t pc)
{
    switch (bpType) {
        case STATIC:
            return TAKEN;

        case GSHARE:
            return make_gshare_prediction(pc);

        case TOURNAMENT:
            return make_tournament_prediction(pc);

        case CUSTOM:
            return make_custom_prediction(pc);
            
        default:
            break;
    }

    // If there is not a compatable bpType then return NOTTAKEN
    return NOTTAKEN;
}

// --- train functions ---

void train_gshare(uint32_t pc, uint8_t outcome)
{
    train_counter(gshare_counters, (pc ^ global_history) & history_mask, outcome);
    global_history = ((global_history << 1) | outcome) & history_mask;
}

void train_tournament(uint32_t pc, uint8_t outcome)
{
    uint32_t pc_mask = (UINT32_C(1) << pcIndexBits) - 1;
    uint32_t local_mask = (UINT32_C(1) << lhistoryBits) - 1;
    uint32_t pc_index = pc & pc_mask;
    uint32_t global_index = global_history;
    uint32_t local_index = local_history[pc_index];

    uint8_t global_guess = read_counter(global_prediction, global_index) >= WT ? TAKEN : NOTTAKEN;
    uint8_t local_guess = read_counter(local_prediction, local_index) >= WT ? TAKEN : NOTTAKEN;

    train_counter(global_prediction, global_index, outcome);
    train_counter(local_prediction, local_index, outcome);

    if (global_guess != local_guess)
    {
        uint8_t direction = global_guess == outcome ? TAKEN : NOTTAKEN;
        train_counter(chooser, global_index, direction);
    }

    global_history = ((global_index << 1) | outcome) & history_mask;
    local_history[pc_index] = ((local_index << 1) | outcome) & local_mask;
}

void train_custom(uint32_t pc, uint8_t outcome)
{
    //TODO: Implement custom training
}

void train_predictor(uint32_t pc, uint8_t outcome)
{
    switch (bpType)
    {
        case STATIC:
            break;

        case GSHARE:
            train_gshare(pc, outcome);
            break;

        case TOURNAMENT:
            train_tournament(pc, outcome);
            break;

        case CUSTOM:
            train_custom(pc, outcome);
            break;

        default:
            break;
    }
}
