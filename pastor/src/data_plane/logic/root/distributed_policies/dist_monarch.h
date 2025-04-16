#ifndef DISTMONARCH_POLICIES_H
#define DISTMONARCH_POLICIES_H

#include "../../../../helpers/logger.h"
#include "../../metadata/metadata_container_service.h"
#include "../storage_drivers/data_storage_driver.h"
#include "../storage_drivers/file_system_driver.h"
#include "policy.h"
#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>
#include <map>
#include <string>
#include <vector>

class DistMonarchPolicy : public Policy {
private:
  bool informs_workers_about_placements_ = true;
  bool reshapes_to_full_request_ = true;
  bool receives_updates_ = true;
  bool performs_eviction_ = false;

public:
  std::string self_ip;
  std::vector<std::string> workers_ip;
  boost::shared_mutex *erase_mutex;
  boost::shared_mutex *worker_files_mutex;
  std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching;
  std::map<std::string, std::vector<std::string>> worker_files_map;
  Logger *debug_logger;
  std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix;
  int *matrix_index;
  MetadataContainerService<FileInfo> *metadata_container;
  bool use_mercury;

  bool performs_eviction();
  std::vector<std::string>
  get_files_that_worker_is_responsible_for(std::string self_ip);
  bool informs_workers_about_placements();
  bool reshapes_to_full_request();
  bool receives_updates();
  bool should_store_file(std::string self_ip, FileInfo *fi);
  void update(std::string worker, std::string file);
  ssize_t get_data_from_other_workers(FileInfo *fi, uint64_t offset, size_t n,
                                      char *result);
  void mem_prefetcher(std::string worker, char *result, FileInfo *fi,
                      ssize_t requested_size);
  ssize_t get_file(std::string file_name, int offset, int size, char *buf);
  FileSystemDriver *get_fs_driver(int level);

  void set_metadata_container(
      MetadataContainerService<FileInfo> *metadata_container_);

  virtual void debug_write(const std::string &msg);

  DistMonarchPolicy(
      std::string self_ip, std::vector<std::string> workers_ip,
      boost::shared_mutex *worker_files_mutex,
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      Logger *debug_logger,
      std::vector<std::vector<DataStorageDriver *>>
          *storage_hierarchical_matrix,
      int *matrix_index, int use_mercury);
};

#endif // DISTMONARCH_POLICIES_H