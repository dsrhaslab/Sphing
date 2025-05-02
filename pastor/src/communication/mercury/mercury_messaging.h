#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "src/communication/messaging.h"
#include <mercury.h>
#include <mutex>

#define TRANSFER_PROTOCOL "ofi+verbs"
#define TRANSFER_DEVICE ""

class MercuryMessaging : public Messaging {

private:
  static std::mutex singleton_mutex_;

protected:
  MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip,
    Policy *policy);
  ~MercuryMessaging() {};

public:
  hg_class_t *rpc_updater_class = NULL;
  hg_class_t *rpc_exchanger_class = NULL;
  hg_context_t *rpc_updater_context = NULL;
  hg_context_t *rpc_exchanger_context = NULL;
  hg_id_t rpc_updater_id;
  hg_id_t rpc_exchanger_id;
  Policy *policy;
  
  std::string self_ip;
  std::vector<std::string> workers_ip;
  
  std::mutex updater_mutex;
  std::mutex exchanger_mutex;
  
  static MercuryMessaging *singleton;
  MercuryMessaging(MercuryMessaging &other) = delete;
  void operator=(const MercuryMessaging) = delete;
  static MercuryMessaging *Get_Instance(std::string self_ip, 
                                 std::vector<std::string> workers_ip,
                                 Policy *policy);
  static MercuryMessaging *Get_Instance();
  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, std::string self_ip,
                 Policy *policy);
  void sender(hg_handle_t handle);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);

  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);

  virtual void debug_write(const std::string &msg);
};

#endif // MERCURY_MESSAGING_H