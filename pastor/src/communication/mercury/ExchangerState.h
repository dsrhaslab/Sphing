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

class ExchangerState {
public:
    ExchangerState(hg_handle_t handle);
    ExchangerState::ExchangerState();
    ExchangerState::ExchangerState(hg_handle_t handle);
    ExchangerState::ExchangerState(hg_bulk_t bulk_handle);
    ExchangerState::~ExchangerState();

    void *buffer;
    hg_handle_t handle;
    hg_bulk_t bulk_handle;

    pthread_cond_t  done_cond  = PTHREAD_COND_INITIALIZER;
    pthread_mutex_t done_mutex = PTHREAD_MUTEX_INITIALIZER;

    exchanger_rpc_in_t in;
    exchanger_rpc_out_t out;
};

#endif // __EXCHANGER_STATE_H__