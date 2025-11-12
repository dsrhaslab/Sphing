#ifndef __EXCHANGER_STATE_H__
#define __EXCHANGER_STATE_H__

#include "ExchangerRPC.h"

#include <mercury_types.h>
#include <cstdint>
#include <cstdlib>
#include <mercury_bulk.h>
#include <mercury_macros.h>
#include <mercury_proc_string.h>
#include <mercury_types.h>
#include <sys/types.h>
#include <pthread.h>

typedef enum input_type {NONE, INPUT, OUTPUT} input_type;

class ExchangerState {
public:
    ExchangerState();
    ExchangerState(hg_handle_t handle);
    ExchangerState(hg_bulk_t bulk_handle);
    ~ExchangerState();

    void Get_Input();
    void Get_Output();

    input_type type = NONE;

    void *buffer = NULL;
    hg_handle_t handle = NULL;
    hg_bulk_t bulk_handle = NULL;
    
    exchanger_rpc_in_t in;
    exchanger_rpc_out_t out;

    bool            cond       = false;
    pthread_cond_t  done_cond  = PTHREAD_COND_INITIALIZER;
    pthread_mutex_t done_mutex = PTHREAD_MUTEX_INITIALIZER;

    Logger *debug_logger;
};

#endif // __EXCHANGER_STATE_H__