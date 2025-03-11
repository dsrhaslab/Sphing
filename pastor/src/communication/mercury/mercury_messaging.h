#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "../messaging.h"
#include <mercury.h>
#include <mutex>

#define TRANSFER_PROTOCOL "ofi+verbs"
#define TRANSFER_DEVICE ""

class MercuryMessaging : public Messaging {
public:
  static MercuryMessaging *singleton;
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

  MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip,
                   Policy *policy);
};

#endif // MERCURY_MESSAGING_H