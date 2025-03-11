#ifndef MESSAGING_H
#define MESSAGING_H

#include "../data_plane/logic/metadata/metadata_container_service.h"
#include "../data_plane/logic/root/distributed_policies/policy.h"
#include "../helpers/logger.h"
#include <string>
#include <vector>

class Messaging {
public:
  Logger *debug_logger;
  std::string self_ip;
  std::vector<std::string> workers_ip;

  virtual void debug_write(const std::string &msg) = 0;

  virtual void updater(Policy *policy) = 0;
  virtual void exchanger(std::vector<std::string> workers_ip,
                         std::string self_ip, Policy *policy) = 0;
  virtual ssize_t send_exchange_request(std::string worker, FileInfo *fi,
                                        char *result, uint64_t offset,
                                        size_t requested_size,
                                        Logger *debug_logger) = 0;
  virtual void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                           std::string self_ip,
                                           FileInfo *fi) = 0;
};

#endif // MESSAGING_H