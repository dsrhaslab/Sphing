#ifndef NAIVE_REPLICATION_POLICIES_H
#define NAIVE_REPLICATION_POLICIES_H

#include "src/helpers/logger.h"
#include "src/data_plane/logic/metadata/file_info.h"
#include "src/data_plane/logic/metadata/metadata_container_service.h"
#include "src/data_plane/logic/root/storage_drivers/data_storage_driver.h"
#include "src/data_plane/logic/root/storage_drivers/file_system_driver.h"
#include "src/data_plane/logic/root/distributed_policies/policy.h"
#include "src/data_plane/logic/root/hierarchical_data_plane.h"
#include "worker_chooser_strategies/worker_chooser.h"
#include "worker_chooser_strategies/choose_first_worker.h"
#include "worker_chooser_strategies/choose_random_worker.h"
#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>
#include <map>
#include <string>
#include <vector>

class NaiveReplication : public Policy {
private:
  bool informs_workers_about_placements_ = true;
  bool reshapes_to_full_request_ = true;
  bool receives_updates_ = true;
  bool performs_eviction_ = false;
  uint replication_factor = 2;

public:
  bool does_prefetch = false;
  std::atomic_uint64_t total_bytes_read = 0;
  std::string self_ip;
  std::vector<std::string> workers_ip;
  boost::shared_mutex *erase_mutex;
  std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching;
  std::map<std::string, std::pair<std::vector<std::string>, int>> file_workers_map;
  Logger *debug_logger;
  HierarchicalDataPlane *data_plane;
  std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix;
  int *matrix_index;
  MetadataContainerService<FileInfo> *metadata_container;
  bool use_mercury;
  bool random_peer = true;
  WorkerChooser *worker_chooser;

  uint64_t get_total_bytes_read();
  bool performs_eviction();
  std::vector<std::string>
  get_files_that_worker_is_responsible_for(std::string self_ip);
  bool informs_workers_about_placements();
  bool reshapes_to_full_request();
  bool receives_updates();
  bool should_store_file(std::string self_ip, FileInfo *fi);
  std::string choose_worker_for_file();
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

  NaiveReplication(
      std::string self_ip, std::vector<std::string> workers_ip,
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      Logger *debug_logger,
      HierarchicalDataPlane *data_plane,
      std::vector<std::vector<DataStorageDriver *>>
          *storage_hierarchical_matrix,
      int *matrix_index, int use_mercury);
};

#endif // NAIVE_REPLICATION_POLICIES_H