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

typedef enum input_state {INPUT, OUTPUT} input_state;

class ExchangerState {
public:
    ExchangerState();
    ExchangerState(hg_handle_t handle);
    ExchangerState(hg_bulk_t bulk_handle);
    ~ExchangerState();

    void Get_Input();
    void Get_Output();

    input_state input_state;

    void *buffer = NULL;
    hg_handle_t handle = NULL;
    hg_bulk_t bulk_handle = NULL;
    
    exchanger_rpc_in_t in;
    exchanger_rpc_out_t out;

    pthread_cond_t  done_cond  = PTHREAD_COND_INITIALIZER;
    pthread_mutex_t done_mutex = PTHREAD_MUTEX_INITIALIZER;
};

#endif // __EXCHANGER_STATE_H__