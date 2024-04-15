#ifndef DISTMONARCH_POLICIES_H
#define DISTMONARCH_POLICIES_H

#include "../../../../helpers/logger.h"
#include "../../metadata/placed_file_info.h"
#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>
#include <map>
#include <string>
#include <vector>

class DistMonarchPolicy {
public:
  boost::shared_mutex *erase_mutex;
  std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching;
  std::map<std::string, std::vector<std::string>> *worker_files_map;
  Logger *debug_logger;

  void update(std::string worker, std::string file);
  ssize_t get_data_from_other_workers(std::string self_ip,
                                      std::vector<std::string> workers_ip,
                                      FileInfo *fi, uint64_t offset, size_t n,
                                      char *result);
  void DistMonarchPolicy::mem_prefetcher(std::string worker, char *result,
                                         FileInfo *fi, ssize_t requested_size);

  DistMonarchPolicy(
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      std::map<std::string, std::vector<std::string>> *worker_files_map,
      Logger *debug_logger);
};

#endif // DISTMONARCH_POLICIES_H