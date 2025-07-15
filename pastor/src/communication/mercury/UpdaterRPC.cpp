#include "UpdaterRPC.h"
#include "mercury_messaging.h"
#include "ExchangerState.h"

#include <cassert>
#include <mercury_macros.h>
#include <mercury_types.h>
#include <pthread.h>

#ifndef _debug_write
#define _debug_write(msg) UpdaterRPC::debug_logger->_write(std::string("[UpdaterRPC]: ") + msg)
#endif

Logger *UpdaterRPC::debug_logger;

UpdaterRPC::UpdaterRPC(Mercury_Engine* mercury_engine, Logger *debug_logger_) {

    UpdaterRPC::debug_logger = debug_logger_;

    this->mercury_engine = mercury_engine;

    this->hg_id = MERCURY_REGISTER(
        mercury_engine->hg_class,
        "updater_rpc",
        updater_rpc_in_t,
        void,
        UpdaterRPC::rpc_call);

    HG_Registered_disable_response(mercury_engine->hg_class, hg_id, HG_TRUE);

    _debug_write("RPC Registered");
}

UpdaterRPC::~UpdaterRPC() {
    HG_Deregister(this->mercury_engine->hg_class, this->hg_id);
    _debug_write("RPC destroyed");
}

void UpdaterRPC::run_RPC(std::vector<std::string> &workers_ip, const std::string &self_ip, FileInfo *fi) {

    _debug_write(self_ip + ": Inform_Placement_To_Workers: Start, filename: " + fi->get_name());
    hg_addr_t worker_addr;
    for (std::string worker : workers_ip) {
        std::string addr = std::string(TRANSFER_PROTOCOL) + "://" +
                        TRANSFER_DEVICE + worker + ":" + std::to_string(PORT);
        mercury_engine->address_lookup(addr.c_str(), &worker_addr);

        /* create handle to represent this rpc operation */
        hg_handle_t handle;
        mercury_engine->create_hg_handler(worker_addr, this->hg_id, &handle);

        updater_rpc_in_t input;
        input.filename = (char *) malloc(sizeof(char)*(fi->get_name().length()+1));
        snprintf(input.filename, fi->get_name().length()+1, "%s", fi->get_name().c_str());
        input.worker = self_ip.c_str();

        _debug_write(self_ip + ": Informing " + worker + " of file " + input.filename);
        hg_return_t ret;
        ret = HG_Forward(handle, NULL, NULL, &input);
        assert(ret == 0);

        /* clean up resources consumed by this rpc */
        HG_Destroy(handle);

        mercury_engine->address_free(worker_addr);
    }
}

hg_return_t UpdaterRPC::rpc_call(hg_handle_t handle) {

  MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
  hg_return_t ret;
  updater_rpc_in_t input;

  /* decode input */
  ret = HG_Get_input(handle, &input);
  assert(ret == HG_SUCCESS);

  std::string file(input.filename);
  std::string worker(input.worker);

  _debug_write(singleton->self_ip + ": Triggered Updater Handler. filename: " + file + "; worker: " + worker);

  singleton->policy->update(worker, file);

  return HG_SUCCESS;
}