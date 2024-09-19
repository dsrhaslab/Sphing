#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "../messaging.h"
#include <mercury.h>

#define TRANSFER_PROTOCOL "ofi+verbs;ofi_rxm"
#define TRANSFER_DEVICE   "mlx5_0"

class MercuryMessaging : public Messaging {
public:
  hg_class_t *rpc_updater_class;
  hg_class_t *rpc_exchanger_class;
  hg_context_t *rpc_updater_context;
  hg_context_t *rpc_exchanger_context;
  hg_id_t rpc_updater_id;
  hg_id_t rpc_exchanger_id;
  Policy *policy;

  std::string self_ip;
  std::vector<std::string> workers_ip;

  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, std::string self_ip,
                 Policy *policy);
  void sender(hg_handle_t handle);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);

  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);

  MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip,
                   Policy *policy);
};

static MercuryMessaging *singleton = NULL;

#endif // MERCURY_MESSAGING_H