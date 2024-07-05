#ifndef MERCURY_MESSAGING_H
#define MERCURY_MESSAGING_H

#include "../../data_plane/logic/metadata/metadata_container_service.h"
#include "../../data_plane/logic/root/distributed_policies/policy.h"
#include "../../helpers/logger.h"
#include "mercury_engine.h"
#include <string>
#include <vector>

class MercuryMessaging {
public:
  std::string self_ip;
  std::vector<std::string> workers_ip;

  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, std::string self_ip,
                 Policy *policy);
  void sender(int client, std::string self_ip, std::string file, int offset,
              int size, Policy *policy);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);
  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);

  MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip);
};

#endif // MERCURY_MESSAGING_H