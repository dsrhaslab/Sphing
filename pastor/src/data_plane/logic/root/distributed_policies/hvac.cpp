#include "hvac.h"
#include "../../../../communication/communication.h"

bool HVACPolicy::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool HVACPolicy::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool HVACPolicy::should_store_file(std::string self_ip, FileInfo *fi) {
  bool answer = hash_ring->is_worker_responsible(fi->get_name(), self_ip);
  if (answer) {
    worker_files_map[self_ip].push_back(fi->get_name());
  }
  return answer;
}

bool HVACPolicy::receives_updates() { return receives_updates_; }

void HVACPolicy::update(std::string worker, std::string file) {
  return;
} // does not update known workers and files, there aren't any flood messages
// informing about new files or workers

FileSystemDriver *HVACPolicy::get_fs_driver(int level) {
  auto *driver = (*storage_hierarchical_matrix)[*matrix_index][level];
  if (driver->alloc_type()) {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  }
  return (FileSystemDriver *)driver;
}

ssize_t HVACPolicy::get_data_from_other_workers(FileInfo *fi, uint64_t offset,
                                                size_t n, char *result) {
  std::string responsible_worker =
      hash_ring->get_responsible_worker(fi->get_name());
  if (responsible_worker != self_ip) {

    worker_files_map[responsible_worker].push_back(fi->get_name());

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

ssize_t HVACPolicy::get_file(std::string file, int offset, int size,
                             char *buf) {

  auto *fi = metadata_container->get_metadata(
      file); // sus -> como é que o metadata_container sabe sempre esta info?
  auto m_pread = (libc_pread_t)dlsym(RTLD_NEXT, "pread");
  ssize_t r;
  int fd;

  if (fcntl(fi->get_file_descriptor(fi->get_storage_level()), F_GETFD) == 0) {
    fd = fi->get_file_descriptor(fi->get_storage_level());
    r = m_pread(fi->get_file_descriptor(fi->get_storage_level()), buf, size,
                static_cast<off_t>(offset));
  } else {
    auto level = fi->get_storage_level();
    auto f = File(fi);

    get_fs_driver(level)->open_descriptor(fi, O_RDONLY, false, true);
    fd = fi->get_file_descriptor(level);
    r = m_pread(fd, buf, size, static_cast<off_t>(offset));
    get_fs_driver(level)->close_descriptor(fi, true);
  }

  if (r <= 0) {
    std::cout << self_ip << " tried reading " << size << " from "
              << fi->get_name() << " on offset " << offset << "and read" << r
              << " characters." << std::endl;
  }

  return r;
}

std::vector<std::string>
HVACPolicy::get_files_that_worker_is_responsible_for(std::string self_ip) {
  std::vector<std::string> files;
  for (auto &file : worker_files_map[self_ip]) {
    files.push_back(file);
  }
  return files;
}

bool HVACPolicy::performs_eviction() { return performs_eviction_; }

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