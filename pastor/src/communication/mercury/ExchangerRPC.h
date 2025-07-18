#ifndef __EXCHANGER_RPC_H__
#define __EXCHANGER_RPC_H__

#include "mercury_engine.h"

#include "src/helpers/logger.h"
#include "src/communication/messaging.h"

#include <mercury_core_types.h>
#include <cstdint>
#include <cstdlib>
#include <mercury.h>
#include <mercury_config.h>
#include <mercury_core_types.h>
#include <mercury_macros.h>
#include <mercury_proc_string.h>
#include <mercury_types.h>
#include <sys/types.h>

MERCURY_GEN_PROC(exchanger_rpc_in_t,
    ((hg_const_string_t)(filename))((uint32_t)(offset))((uint64_t)(requested_size))((hg_bulk_t)(bulk_handle)))
        
MERCURY_GEN_PROC(exchanger_rpc_out_t, ((uint64_t)(ret)))

class ExchangerRPC {
public:
    static Logger *debug_logger;
    ExchangerRPC(Mercury_Engine *mercury_engine, Logger *debug_logger);
    ExchangerRPC() = default;
    ~ExchangerRPC();

    ssize_t run_RPC(
        const std::string &self_ip,
        const std::string &worker, 
        FileInfo *fi, 
        uint32_t offset, 
        uint64_t requested_size, 
        char *result
    );
    
private:

    hg_id_t hg_id;
    Mercury_Engine* mercury_engine;

    static hg_return_t ExchangerRPC::sender(hg_handle_t handle);
    // function triggered on remote when calling rpc
    static hg_return_t rpc_call(hg_handle_t handle);
    /* callback triggered upon receipt of rpc response */
    static hg_return_t rpc_callback(const struct hg_cb_info* info);
    static hg_return_t rpc_bt_callback(const struct hg_cb_info* info);

};

#endif //__EXCHANGER_RPC_H__




