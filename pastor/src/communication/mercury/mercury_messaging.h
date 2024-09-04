#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "../../data_plane/logic/metadata/metadata_container_service.h"
#include "../../data_plane/logic/root/distributed_policies/policy.h"
#include "../../helpers/logger.h"
#include "../messaging.h"
#include "mercury_types.h"
#include <string>
#include <vector>

#define TRANSFER_PROTOCOL "verbs"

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
  std::string transfer_protocol;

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

static MercuryMessaging *singleton;

#endif // MERCURY_MESSAGING_H