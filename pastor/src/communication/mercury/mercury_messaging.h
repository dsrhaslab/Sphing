#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "src/communication/messaging.h"
#include "UpdaterRPC.h"
#include "ExchangerRPC.h"
#include "mercury_engine.h"
#include <mercury.h>
#include <mutex>
#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>

#define PORT 50051
#define TRANSFER_PROTOCOL "ofi+verbs"
#define TRANSFER_DEVICE ""

class MercuryMessaging : public Messaging {

private:
  static boost::shared_mutex singleton_mutex_;

protected:
  MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip,
    Policy *policy, Logger *debug_logger);
  ~MercuryMessaging();

public:
  hg_id_t rpc_updater_id;
  hg_id_t rpc_exchanger_id;
  Policy *policy;
  Mercury_Engine *mercury_engine;
  UpdaterRPC *updater_rpc;
  ExchangerRPC *exchanger_rpc;
  
  Logger *debug_logger;
  
  std::string self_ip;
  std::vector<std::string> workers_ip;
  
  std::mutex updater_mutex;
  std::mutex exchanger_mutex;

  std::map<std::string, hg_addr_t> worker_addr_map;
  
  static MercuryMessaging *singleton;
  MercuryMessaging(MercuryMessaging &other) = delete;
  void operator=(const MercuryMessaging) = delete;
  static MercuryMessaging *Get_Instance(std::string self_ip, 
                                 std::vector<std::string> workers_ip,
                                 Policy *policy, Logger *debug_logger);
  static MercuryMessaging *Get_Instance();
  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, const std::string self_ip,
                 Policy *policy);
  void sender(hg_handle_t handle);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);

  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);
};

#endif // MERCURY_MESSAGING_H