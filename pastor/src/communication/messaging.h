#ifndef MESSAGING_H
#define MESSAGING_H

#include "src/data_plane/logic/metadata/metadata_container_service.h"
#include "src/data_plane/logic/root/distributed_policies/policy.h"
#include "src/helpers/logger.h"
#include <string>
#include <vector>

class Messaging {
public:
  Logger *debug_logger;
  std::string self_ip;
  std::vector<std::string> workers_ip;

  virtual void updater(Policy *policy) = 0;
  virtual void exchanger(std::vector<std::string> workers_ip,
                         const std::string self_ip, Policy *policy) = 0;
  virtual ssize_t send_exchange_request(std::string worker, FileInfo *fi,
                                        char *result, uint64_t offset,
                                        size_t requested_size,
                                        Logger *debug_logger) = 0;
  virtual void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                           std::string self_ip,
                                           FileInfo *fi) = 0;
};

#endif // MESSAGING_H