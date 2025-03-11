#ifndef HVAC_POLICIES_H
#define HVAC_POLICIES_H

#include "../../../../helpers/consistent_hash_ring.h"
#include "../../../../helpers/logger.h"
#include "../../handlers/control_handler.h"
#include "../../metadata/metadata_container_service.h"
#include "../storage_drivers/data_storage_driver.h"
#include "../storage_drivers/file_system_driver.h"
#include "policy.h"
#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>
#include <map>
#include <string>
#include <vector>

// preciso fazer eviction random por causa das bulk transfers do Mercury
// se um nó tiver responsável por uns dados, mas não os tiver, descarta uns dos
// que tem e vai buscar os novos ao PFS
class HVACPolicy : public Policy {
private:
  bool informs_workers_about_placements_ = false;
  bool reshapes_to_full_request_ =
      true; // has to be true, otherwise it does not work correctly...
  bool receives_updates_ = false;
  bool performs_eviction_ = true;
  int storage_hierarchy_size;

  FileSystemDriver *get_fs_driver(int level);

  Status<ssize_t> base_read_from_storage(FileInfo *fi, char *result,
                                         uint64_t offset, size_t n, int level,
                                         bool _64_option);

public:
  std::string self_ip;
  std::vector<std::string> workers_ip;
  boost::shared_mutex *erase_mutex;
  std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching;
  std::map<std::string, std::vector<std::string>> worker_files_map;
  Logger *debug_logger;
  std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix;
  int *matrix_index;
  MetadataContainerService<FileInfo> *metadata_container;
  ConsistentHashRing *hash_ring;
  ControlHandler *control_handler;
  bool use_mercury;

  bool performs_eviction();
  bool informs_workers_about_placements();
  bool reshapes_to_full_request();
  bool should_store_file(std::string self_ip, FileInfo *fi);
  bool receives_updates();
  void update(std::string worker, std::string file);
  std::vector<std::string>
  get_files_that_worker_is_responsible_for(std::string self_ip);
  ssize_t get_data_from_other_workers(FileInfo *fi, uint64_t offset, size_t n,
                                      char *result);
  void mem_prefetcher(std::string worker, char *result, FileInfo *fi,
                      ssize_t requested_size);
  ssize_t get_file(std::string file_name, int offset, int size, char *buf);
  void set_metadata_container(
      MetadataContainerService<FileInfo> *metadata_container_);

  virtual void debug_write(const std::string &msg);

  HVACPolicy(
      std::string self_ip, std::vector<std::string> workers_ip,
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      Logger *debug_logger,
      std::vector<std::vector<DataStorageDriver *>>
          *storage_hierarchical_matrix,
      int *matrix_index, int hierarchy_size, ControlHandler *control_handler,
      int use_mercury);
};

#endif // HVAC_POLICIES_H
