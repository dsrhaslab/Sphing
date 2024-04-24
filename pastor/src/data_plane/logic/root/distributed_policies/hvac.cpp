/*#include "hvac.h"
#include "../../../../communication/communication.h"

bool HVACPolicy::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool HVACPolicy::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool HVACPolicy::should_store_file(std::string self_ip, FileInfo *fi) {
  return hash_ring->is_worker_responsible(fi->get_name(), self_ip);
}

bool HVACPolicy::receives_updates() { return receives_updates_; }

void HVACPolicy::update(std::string worker, std::string file) {
  return;
} // does not update known workers and files, there aren't any flood messages
  // informing about new files or workers

ssize_t HVACPolicy::get_data_from_other_workers(FileInfo *fi, uint64_t offset,
                                                size_t n, char *result) {
  std::string responsible_worker =
      hash_ring->get_responsible_worker(fi->get_name());
  if (responsible_worker != self_ip) {

    size_t requested_size =
        n + offset > fi->_get_size() ? fi->_get_size() - offset : n;

    ssize_t r = -3;
    int count = 0;
    while (!(r > 0) && count < 1) {

#if defined(INCLUDE_TCP)
      TcpMessaging *tcp_messaging = new TcpMessaging(self_ip, workers_ip);
      r = tcp_messaging->send_exchange_request(
          responsible_worker, fi, result, offset, requested_size, debug_logger);
#endif
      count++;
    }
    if (r > 0)
      return r;
  }
  return 0;
}

void HVACPolicy::mem_prefetcher(std::string worker, char *result, FileInfo *fi,
                                ssize_t requested_size) {
  return; // TODO: HVAC does prefetching??? this is future work for HVAC
}

HVACPolicy::HVACPolicy(
    std::string self_ip_, std::vector<std::string> workers_ip_,
    boost::shared_mutex *erase_mutex_,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching_,
    Logger *debug_logger_,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix_,
    int *matrix_index_,
    MetadataContainerService<FileInfo> *metadata_container_) {
  self_ip = self_ip_;
  workers_ip = workers_ip_;
  erase_mutex = erase_mutex_;
  files_caching = files_caching_;
  debug_logger = debug_logger_;
  storage_hierarchical_matrix = storage_hierarchical_matrix_;
  matrix_index = matrix_index_;
  metadata_container = metadata_container_;
  hash_ring = new ConsistentHashRing(workers_ip_);
}
*/