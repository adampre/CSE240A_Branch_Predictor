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
static uint32_t tournament_global_mask;
static uint32_t tournament_local_mask;
static uint32_t tournament_pc_mask;
static uint8_t *local_prediction;

static uint8_t *custom_chooser;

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

    size_t state_bytes =    sizeof global_history + 
                            sizeof history_mask +
                            sizeof gshare_counters + 
                            sizeof global_prediction + 
                            sizeof chooser +
                            sizeof local_history + 
                            sizeof local_prediction +
                            sizeof tournament_global_mask + 
                            sizeof tournament_local_mask +
                            sizeof tournament_pc_mask +
                            sizeof custom_chooser;

    if (table_bytes + state_bytes > budget_bytes) 
    {
        fprintf(stderr, "Predictor configuration exceeds the storage budget.\n");
        exit(EXIT_FAILURE);
    }
}

static void *allocate_table(size_t bytes, uint8_t fill)
{
    void *table = malloc(bytes);

    if (table == NULL) 
    {
        fprintf(stderr, "Could not allocate predictor storage.\n");
        exit(EXIT_FAILURE);
    }
    
    memset(table, fill, bytes);
    return table;
}

// --- init functions ---

void init_gshare(int global_bits)
{
    uint32_t global_count = entry_count(global_bits);
    size_t bytes = counter_bytes(global_count);
    check_budget(bytes);
    gshare_counters = allocate_table(bytes, WN * 0x55u);
    history_mask = global_count - 1;
}

void init_tournament(int global_bits, int local_bits, int pc_bits)
{
    uint32_t global_count = entry_count(global_bits);
    uint32_t local_count = entry_count(local_bits);
    uint32_t pc_count = entry_count(pc_bits);
    size_t global_bytes = counter_bytes(global_count);
    size_t local_bytes = counter_bytes(local_count);
    uint64_t history_bytes = (uint64_t)pc_count * sizeof *local_history;
    size_t gshare_bytes = gshare_counters ? counter_bytes(history_mask + 1) : 0;
    size_t custom_chooser_bytes = bpType == CUSTOM ? global_bytes : 0;
    check_budget(gshare_bytes + 2u * global_bytes + local_bytes + history_bytes +
                 custom_chooser_bytes);

    tournament_global_mask = global_count - 1;
    tournament_local_mask = local_count - 1;
    tournament_pc_mask = pc_count - 1;
    if (gshare_counters == NULL)
        history_mask = tournament_global_mask;

    global_prediction = allocate_table(global_bytes, WN * 0x55u);
    chooser = allocate_table(global_bytes, WT * 0x55u);
    local_history = allocate_table(history_bytes, 0);
    local_prediction = allocate_table(local_bytes, WN * 0x55u);
}

void init_custom()
{
    init_gshare(13);
    init_tournament(9, 10, 10);

    custom_chooser = allocate_table(counter_bytes(tournament_global_mask + 1), WT * 0x55u);
}

void init_predictor()
{
    free(gshare_counters);
    free(global_prediction);
    free(chooser);
    free(local_history);
    free(local_prediction);
    free(custom_chooser);
    gshare_counters = NULL;
    global_prediction = NULL;
    chooser = NULL;
    local_history = NULL;
    local_prediction = NULL;
    custom_chooser = NULL;

    history_mask = 0;
    global_history = 0;

    switch (bpType)
    {
        case STATIC:
            break;

        case GSHARE:
            init_gshare(ghistoryBits);
            break;

        case TOURNAMENT:
            init_tournament(ghistoryBits, lhistoryBits, pcIndexBits);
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
    uint32_t global_index = global_history & tournament_global_mask;
    uint8_t global_guess = read_counter(global_prediction, global_index) >= WT ? TAKEN : NOTTAKEN;
    uint32_t pc_index = pc & tournament_pc_mask;
    uint8_t local_guess = read_counter(local_prediction, local_history[pc_index]) >= WT ? TAKEN : NOTTAKEN;

    return read_counter(chooser, global_index) >= WT ? global_guess : local_guess;
}

uint8_t make_custom_prediction(uint32_t pc)
{
    uint8_t gshare_guess = make_gshare_prediction(pc);
    uint8_t tournament_guess = make_tournament_prediction(pc);

    uint32_t chooser_index = global_history & tournament_global_mask;
    uint8_t preference = read_counter(custom_chooser, chooser_index);

    return preference >= WT ? gshare_guess : tournament_guess;
}

uint8_t make_prediction(uint32_t pc)
{
    switch (bpType) 
    {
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

    return NOTTAKEN;
}

// --- train functions ---

void train_gshare(uint32_t pc, uint8_t outcome)
{
    train_counter(gshare_counters, (pc ^ global_history) & history_mask, outcome);
}

void train_tournament(uint32_t pc, uint8_t outcome)
{
    uint32_t pc_index = pc & tournament_pc_mask;
    uint32_t global_index = global_history & tournament_global_mask;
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

    local_history[pc_index] = ((local_index << 1) | outcome) & tournament_local_mask;
}

void train_custom(uint32_t pc, uint8_t outcome)
{
    uint32_t chooser_index = global_history & tournament_global_mask;
    uint8_t gshare_guess = make_gshare_prediction(pc);
    uint8_t tournament_guess = make_tournament_prediction(pc);

    if (gshare_guess != tournament_guess)
    {
        uint8_t direction = gshare_guess == outcome ? TAKEN : NOTTAKEN;
        train_counter(custom_chooser, chooser_index, direction);
    }

    train_gshare(pc, outcome);
    train_tournament(pc, outcome);
}

void train_predictor(uint32_t pc, uint8_t outcome)
{
    switch (bpType)
    {
        case STATIC:
            return;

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
            return;
    }

    global_history = ((global_history << 1) | outcome) & history_mask;
}
