#ifndef __UPDATER_RPC_H__
#define __UPDATER_RPC_H__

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

MERCURY_GEN_PROC(updater_rpc_in_t, ((hg_const_string_t)(filename))((hg_const_string_t)(worker)))

class UpdaterRPC {
public:
    static Logger *debug_logger;
    UpdaterRPC(Mercury_Engine* mercury_engine, Logger *debug_logger);
    UpdaterRPC() = default;
    ~UpdaterRPC();

    void run_RPC(
        std::vector<std::string> &workers_ip, 
        const std::string &self_ip, 
        FileInfo *fi
    );
    
private:

    hg_id_t hg_id;
    Mercury_Engine* mercury_engine;

    // function triggered on remote when calling rpc
    static hg_return_t rpc_call(hg_handle_t handle);

};

#endif //__UPDATER_RPC_H__




