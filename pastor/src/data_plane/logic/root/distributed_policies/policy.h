#ifndef POLICY_H
#define POLICY_H

#include "../../metadata/metadata_container_service.h"
#include "../../metadata/file_info.h"
#include <string>
#include <vector>

class Policy {
public:
  bool does_prefetch;
  virtual uint64_t get_total_bytes_read() = 0;
  virtual std::vector<std::string>
  get_files_that_worker_is_responsible_for(std::string self_ip) = 0;
  virtual bool performs_eviction() = 0;
  virtual bool informs_workers_about_placements() = 0;
  virtual bool reshapes_to_full_request() = 0;
  virtual bool receives_updates() = 0;
  virtual bool should_store_file(std::string self_ip, FileInfo *fi) = 0;
  virtual void update(std::string worker, std::string file) = 0;
  virtual ssize_t get_data_from_other_workers(FileInfo *fi, uint64_t offset,
                                              size_t n, char *result) = 0;
  virtual ssize_t get_file(std::string file_name, int offset, int size,
                           char *buf) = 0;
  virtual void set_metadata_container(
      MetadataContainerService<FileInfo> *metadata_container_) = 0;
  virtual void debug_write(const std::string &msg) = 0;
};

#endif // POLICY_H