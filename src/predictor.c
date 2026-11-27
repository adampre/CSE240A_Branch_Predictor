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

static uint8_t *gshare_counters;
static uint32_t gshare_index(uint32_t pc)
{
    // Mix the branch address with recent outcomes, then keep the low bits.
    return (pc ^ global_history) & history_mask;
}
static uint8_t update_counter(uint8_t counter, uint8_t outcome)
{
    if (outcome == TAKEN && counter < ST)
        return counter + 1;
    if (outcome == NOTTAKEN && counter > SN)
        return counter - 1;
    return counter;
}

static uint8_t *global_prediction; 
static uint8_t *chooser;
static uint32_t *local_history;
static uint8_t *local_prediction;

// --- init functions ---

void init_gshare()
{
    uint32_t counter_count = UINT32_C(1) << ghistoryBits;
    free(gshare_counters);
    gshare_counters = malloc(counter_count);
    memset(gshare_counters, WN, counter_count);
}

void init_tournament()
{
    uint32_t global_prediction_count = UINT32_C(1) << ghistoryBits;
    free(global_prediction);
    global_prediction = malloc(global_prediction_count);
    memset(global_prediction, WN, global_prediction_count);

    uint32_t chooser_count = UINT32_C(1) << ghistoryBits;
    free(chooser);
    chooser = malloc(chooser_count);
    memset(chooser, WT, chooser_count);

    uint32_t local_history_count = UINT32_C(1) << pcIndexBits;
    free(local_history);
    local_history = malloc(local_history_count * sizeof(uint32_t));
    memset(local_history, 0, local_history_count * sizeof(uint32_t));

    uint32_t local_prediction_count = UINT32_C(1) << lhistoryBits;
    free(local_prediction);
    local_prediction = malloc(local_prediction_count);
    memset(local_prediction, WN, local_prediction_count);
}

void init_custom()
{

}

void init_predictor()
{
    history_mask = (UINT32_C(1) << ghistoryBits) - 1;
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
    return gshare_counters[gshare_index(pc)] >= WT ? TAKEN : NOTTAKEN;
}

uint8_t make_tournament_prediction(uint32_t pc)
{
    //TODO: Implement tournament prediction
    return NOTTAKEN;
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
    uint32_t index = gshare_index(pc);

    gshare_counters[index] = update_counter(gshare_counters[index], outcome);

    global_history = ((global_history << 1) | outcome) & history_mask;
}

void train_tournament(uint32_t pc, uint8_t outcome)
{
    //TODO: Implement tournament training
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
