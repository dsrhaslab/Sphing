/*#ifndef HVAC_POLICIES_H
#define HVAC_POLICIES_H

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

// preciso fazer eviction random por causa das bulk transfers do Mercury
// se um nó tiver responsável por uns dados, mas não os tiver, descarta uns dos
// que tem e vai buscar os novos ao PFS
class HVACPolicy : public Policy {
private:
  bool informs_workers_about_placements_ = true;
  bool reshapes_to_full_request_ = true;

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
  bool informs_workers_about_placements = true;
  bool reshapes_to_full_request = true;

  bool informs_workers_about_placements();
  bool reshapes_to_full_request();
  bool should_store_file(std::string self_ip, FileInfo *fi);
  void update(std::string worker, std::string file);
  ssize_t get_data_from_other_workers(FileInfo *fi, uint64_t offset, size_t n,
                                      char *result);
  void mem_prefetcher(std::string worker, char *result, FileInfo *fi,
                      ssize_t requested_size);

  HVACPolicy(
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      std::map<std::string, std::vector<std::string>> worker_files_map,
      Logger *debug_logger);

  HVACPolicy(
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      Logger *debug_logger);

  HVACPolicy(
      std::string self_ip, std::vector<std::string> workers_ip,
      boost::shared_mutex *erase_mutex,
      std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
      Logger *debug_logger,
      std::vector<std::vector<DataStorageDriver *>>
          *storage_hierarchical_matrix,
      int *matrix_index,
      MetadataContainerService<FileInfo> *metadata_container);
};

#endif // HVAC_POLICIES_H
*/