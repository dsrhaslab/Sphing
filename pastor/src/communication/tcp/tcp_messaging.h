#ifndef TCP_MESSAGING_H
#define TCP_MESSAGING_H

#include "../../data_plane/logic/metadata/metadata_container_service.h"
#include "../../data_plane/logic/root/distributed_policies/policy.h"
#include "../../data_plane/logic/root/storage_drivers/data_storage_driver.h"
#include "../../data_plane/logic/root/storage_drivers/file_system_driver.h"
#include "../../helpers/logger.h"
#include <string>
#include <vector>

class TcpMessaging {
public:
  std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix;
  int *matrix_index;
  MetadataContainerService<FileInfo> *metadata_container;
  std::string self_ip;
  std::vector<std::string> workers_ip;

  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, std::string self_ip);
  void sender(int client, std::string self_ip, std::string file, int offset,
              int size);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);
  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);
  FileSystemDriver *get_fs_driver(int level);

  TcpMessaging(std::string self_ip, std::vector<std::string> workers_ip,
               std::vector<std::vector<DataStorageDriver *>>
                   *storage_hierarchical_matrix,
               MetadataContainerService<FileInfo> *metadata_container,
               int *matrix_index);
};

#endif // TCP_MESSAGING_H