#include "mercury_messaging.h"
#include <arpa/inet.h>
#include <assert.h>
#include <iostream>
#include <mutex>
#include <netdb.h>

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[MercuryMessaging] ") + msg)
#endif

MercuryMessaging *MercuryMessaging::singleton = nullptr;
boost::shared_mutex MercuryMessaging::singleton_mutex_;

void MercuryMessaging::updater(Policy *policy) {

  /* drive progress */
  _debug_write("Create RPC for Updater Handler " + std::to_string((u_int64_t) MercuryMessaging::singleton));
  if (policy->receives_updates()) {
    this->updater_rpc = new UpdaterRPC(this->mercury_engine, this->debug_logger);
  }
}

void MercuryMessaging::exchanger(std::vector<std::string> workers_ip,
                                 const std::string self_ip, Policy *policy) {

  /* drive progress */
  _debug_write("Create RPC for Exchanger Handler " + std::to_string((u_int64_t) MercuryMessaging::singleton));
  this->exchanger_rpc = new ExchangerRPC(this->mercury_engine, this->debug_logger);
}

void MercuryMessaging::sender(hg_handle_t handle) {}

ssize_t MercuryMessaging::send_exchange_request(std::string worker,
                                                FileInfo *fi, char *result,
                                                uint64_t offset,
                                                size_t requested_size,
                                                Logger *debug_logger) {
  return this->exchanger_rpc->run_RPC(self_ip, worker, fi, offset, requested_size, result);
}

void MercuryMessaging::inform_placement_to_workers(
    std::vector<std::string> workers_ip, std::string self_ip, FileInfo *fi) {
  this->updater_rpc->run_RPC(workers_ip, self_ip, fi);
}

MercuryMessaging *MercuryMessaging::Get_Instance(std::string self_ip, 
                                                std::vector<std::string> workers_ip,
                                                Policy *policy,
                                                Logger *debug_logger) {
  boost::unique_lock<boost::shared_mutex> lock(singleton_mutex_);
  if (singleton == nullptr) {
    singleton = new MercuryMessaging(self_ip, workers_ip, policy, debug_logger);
    _debug_write("MercuryMessaging::singleton Setup " + std::to_string((u_int64_t) MercuryMessaging::singleton));
  }
  return singleton;
}

MercuryMessaging *MercuryMessaging::Get_Instance() {
  //boost::shared_lock<boost::shared_mutex> lock(singleton_mutex_);
  assert(singleton != nullptr);
  return singleton;
}

MercuryMessaging::MercuryMessaging(std::string self_ip_,
                                   std::vector<std::string> workers_ip_,
                                   Policy *policy_,
                                   Logger *debug_logger_) {
  
  this->self_ip = self_ip_;
  this->workers_ip = workers_ip_;
  this->policy = policy_;
  this->debug_logger = debug_logger_;

  hg_addr_t merc_addr;
  std::string addr;

  this->mercury_engine = new Mercury_Engine(
    std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE + self_ip + 
    ":" + std::to_string(PORT), HG_TRUE, debug_logger_);

    /*for (std::string worker : workers_ip) {
      addr = std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE +
        worker + ":" + std::to_string(PORT);
    
      mercury_engine->address_lookup(addr.c_str(), &merc_addr);
      worker_addr_map.insert({worker, merc_addr});
    }*/

}

MercuryMessaging::~MercuryMessaging() {

  /*for (std::string worker : workers_ip) {
    mercury_engine->address_free(worker_addr_map[worker]);
  }*/

  delete this->updater_rpc;
  delete this->exchanger_rpc;
  delete this->mercury_engine;
}