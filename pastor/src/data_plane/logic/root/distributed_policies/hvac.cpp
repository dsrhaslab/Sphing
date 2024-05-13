#include "hvac.h"
#include "../../../../communication/communication.h"
#include "../../metadata/placed_file_info.h"

void HVACPolicy::update(std::string worker, std::string file) {
  return;
} // does not update known workers and files, there aren't any flood messages
// informing about new files or workers

ssize_t HVACPolicy::get_data_from_other_workers(FileInfo *fi, uint64_t offset,
                                                size_t n, char *result) {
  std::string responsible_worker =
      hash_ring->get_responsible_worker(fi->get_name());
  if (responsible_worker != self_ip) {
    std::cout << "HVAC responsible_worker: " << responsible_worker << std::endl;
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
  std::cout << "HVAC mem_prefetcher" << std::endl;
  return;
}

FileSystemDriver *HVACPolicy::get_fs_driver(int level) {
  auto *driver = (*storage_hierarchical_matrix)[*matrix_index][level];
  if (driver->alloc_type()) {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  }
  return (FileSystemDriver *)driver;
}

// TODO: fix this
ssize_t HVACPolicy::get_file(std::string file, int offset, int size,
                             char *buf) {
  std::cout << "HVAC get_file " << file << std::endl;
  // print values in metadata_container
  auto *fi = metadata_container->get_metadata(
      file); // sus -> como é que o metadata_container sabe sempre esta info?
             // não sabe e estoura...
  if (!fi) {
    std::cout << "HVAC get_file: file not found" << std::endl;
    Status<ssize_t> read_status =
        base_read_from_storage(fi, buf, offset, size, 0,
                               false); // TODO: fix this...
    // no DistMonarch, quando pede um ficheiro a um worker sabe com certezas que
    // o worker o tem, no HVAC isso não acontece, o worker pode ter de ir buscar
    // o ficheiro à storage. quando vai buscar à storage, tem de atualizar as
    // cenas com essa informação... portanto precisa do control_handler
    // ver linha 400 +/- do hierarchical_data_plane
    if (read_status.state == SUCCESS) {
      if (control_handler->check_placement_validity(
              dynamic_cast<PlacedFileInfo *>(fi))) {
        auto *f = new File(fi, offset, size);
        if (f->is_full_read()) {
          memcpy(f->get_content(), buf, size);
        }
        get_fs_driver(fi->get_storage_level())
            ->open_descriptor(fi, O_RDWR, false, false);
        control_handler->place(f);
      }
    }
  }
  std::cerr << "got file " << fi->get_name() << "with fd "
            << fi->get_file_descriptor(fi->get_storage_level()) << std::endl;
  auto m_pread = (libc_pread_t)dlsym(RTLD_NEXT, "pread");
  ssize_t r;
  int fd;

  if (fcntl(fi->get_file_descriptor(fi->get_storage_level()), F_GETFD) == 0) {
    std::cout << "file descriptor is open" << std::endl;
    fd = fi->get_file_descriptor(fi->get_storage_level());
    r = m_pread(fi->get_file_descriptor(fi->get_storage_level()), buf, size,
                static_cast<off_t>(offset));
    std::cout << "pread done" << std::endl;
  } else {
    std::cout << "file descriptor is closed" << std::endl;
    auto level = fi->get_storage_level();
    auto f = File(fi);
    std::cout << "got file" << std::endl;
    get_fs_driver(level)->open_descriptor(fi, O_RDONLY, false, true);
    std::cout << "opened descriptor" << std::endl;
    fd = fi->get_file_descriptor(level);
    r = m_pread(fd, buf, size, static_cast<off_t>(offset));
    get_fs_driver(level)->close_descriptor(fi, true);
    std::cout << "closed descriptor" << std::endl;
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
  std::cout << "HVACPolicy::get_files_that_worker_is_responsible_for"
            << std::endl;
  std::vector<std::string> files;
  for (auto &file : worker_files_map[self_ip]) {
    files.push_back(file);
  }
  return files;
}

bool HVACPolicy::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool HVACPolicy::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool HVACPolicy::should_store_file(std::string self_ip, FileInfo *fi) {
  std::cout << "HVAC should_store_file" << std::endl;
  bool answer = hash_ring->is_worker_responsible(fi->get_name(), self_ip);
  if (answer) {
    worker_files_map[self_ip].push_back(fi->get_name());
    std::cout << "Yes, " << self_ip << " should store file " << fi->get_name()
              << std::endl;
  }
  return answer;
}

bool HVACPolicy::performs_eviction() { return performs_eviction_; }

bool HVACPolicy::receives_updates() { return receives_updates_; }

Status<ssize_t> HVACPolicy::base_read_from_storage(FileInfo *fi, char *result,
                                                   uint64_t offset, size_t n,
                                                   int level, bool _64_option) {
  Status<ssize_t> s = NOT_FOUND;
  int found_level = level;
  while (s.state == NOT_FOUND && found_level < storage_hierarchy_size) {
    s = (*storage_hierarchical_matrix)[*matrix_index][found_level]->read(
        fi, result, offset, n, _64_option);
    if (s.state == NOT_FOUND)
      found_level += 1;
  }
  if (s.state == NOT_FOUND) {
    std::cerr << "File : " << fi->get_name()
              << " could not be found anywhere. Requested level: " +
                     std::to_string(level) + " max level permitted: " +
                     std::to_string(found_level - 1) +
                     ". Level 0 descriptor: " +
                     std::to_string(fi->get_file_descriptor(0)) +
                     ". Level 1 descriptor: " +
                     std::to_string(fi->get_file_descriptor(1)) +
                     ". Exiting...\n";
    exit(1);
  }

  if (found_level != level) {
    s = MISS;
    // f->get_info()->set_storage_level(found_level);
    std::cout << "File : " << fi->get_name()
              << " cache miss. Target level: " << level
              << " Actual level: " << found_level << std::endl;
  }
  return s;
}

HVACPolicy::HVACPolicy(
    std::string self_ip_, std::vector<std::string> workers_ip_,
    boost::shared_mutex *erase_mutex_,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching_,
    Logger *debug_logger_,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix_,
    int *matrix_index_, MetadataContainerService<FileInfo> *metadata_container_,
    int hierarchy_size, ControlHandler *control_handler_) {
  self_ip = self_ip_;
  workers_ip = workers_ip_;
  erase_mutex = erase_mutex_;
  files_caching = files_caching_;
  debug_logger = debug_logger_;
  storage_hierarchical_matrix = storage_hierarchical_matrix_;
  matrix_index = matrix_index_;
  metadata_container = metadata_container_;
  hash_ring = new ConsistentHashRing(workers_ip_);
  storage_hierarchy_size = hierarchy_size;
  control_handler = control_handler_;
}