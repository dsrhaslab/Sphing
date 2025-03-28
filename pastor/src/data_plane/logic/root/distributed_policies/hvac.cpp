#include "hvac.h"
#include "../../../../communication/mercury/mercury_messaging.h"
#include "../../../../communication/messaging.h"
#include "../../../../communication/tcp/tcp_messaging.h"
#include "../../metadata/placed_file_info.h"

#define MAX_FILE_SIZE 262372333 // biggest file size in TFRecords

void HVACPolicy::update(std::string worker, std::string file) {
  return;
} // does not update known workers and files, there aren't any flood messages
// informing about new files or workers

ssize_t HVACPolicy::get_data_from_other_workers(FileInfo *fi, uint64_t offset,
                                                size_t n, char *result) {
  std::string debug_message;
  std::string responsible_worker =
      hash_ring->get_responsible_worker(fi->get_name());

  if (worker_files_map.find(responsible_worker) == worker_files_map.end()) {
    worker_files_map[responsible_worker] = std::vector<std::string>();
  }

  if (responsible_worker != self_ip) {

    if (std::find(worker_files_map[responsible_worker].begin(),
                  worker_files_map[responsible_worker].end(), fi->get_name()) !=
        worker_files_map[responsible_worker].end()) {
      worker_files_map[responsible_worker].push_back(fi->get_name());
    }

    size_t requested_size =
        n + offset > fi->_get_size() ? fi->_get_size() - offset : n;

    ssize_t r = -3;
    int count = 0;
    /**
     * Lucena: This count variable does nothing of value, as the code does not break at any point
     */
    while (!(r > 0) && count < 1) {
      Messaging *messaging;
      if (use_mercury) {
        messaging = MercuryMessaging::Get_Instance(self_ip, workers_ip, this);
      } else {
        messaging = new TcpMessaging(self_ip, workers_ip, debug_logger);
      }

      debug_message = "Send request to " + responsible_worker + " for file " +
                                  fi->get_name();
      debug_write(debug_message);

      int n_attempts = 0;
      while (r < 0) {
        r = messaging->send_exchange_request(responsible_worker, fi, result,
                                             offset, requested_size,
                                             debug_logger);
        if (r == -1) {
          debug_message = "could not send exchange request to "
                    + responsible_worker + " for file " + fi->get_name()
                    + " will sleep for " + std::to_string(n_attempts + 1) + " seconds.";
          debug_write(debug_message);
          sleep(++n_attempts);
        } else if (r == -2) {
          debug_message = "didn't get response from " + responsible_worker
                    + " for file " + fi->get_name() + " will sleep for "
                    + std::to_string(n_attempts + 1) + " seconds.";
          debug_write(debug_message);
          sleep(++n_attempts);
        }
      }
      count++;
    }

    if (offset == 0 && r == requested_size) { // lança numa thread o prefetcher
                                              // para no caso de TFRecords ir
                                              // buscar o resto dos ficheiros

      std::thread mem_prefetcher(&HVACPolicy::mem_prefetcher, this,
                                 responsible_worker, result, fi,
                                 requested_size);
      mem_prefetcher.detach();
    }

    if (r > 0) {
      return r;
    } else {
      debug_message = "Tried reading " + std::to_string(n) + " from " + fi->get_name()
                + " on offset " + std::to_string(offset) + " and read " + std::to_string(r)
                + " characters.";
      debug_write(debug_message);
    }

  } else if (std::find(worker_files_map[self_ip].begin(),
                       worker_files_map[self_ip].end(),
                       fi->get_name()) != worker_files_map[self_ip].end()) {
    worker_files_map[self_ip].push_back(fi->get_name());
  }
  return 0;
}

void HVACPolicy::mem_prefetcher(std::string worker, char *result, FileInfo *fi,
                                ssize_t requested_size) {
  std::string debug_message = self_ip + ": mem_prefetcher for file " + 
                              fi->get_name() + " located at worker " + worker;
  debug_write(debug_message);

  char *file = new char[MAX_FILE_SIZE];
  if (file == NULL || file == nullptr) {
    return;
  }
  memcpy(file, result, requested_size);
  bool b = false;

  {
    boost::unique_lock<boost::shared_mutex> lock(*erase_mutex);
    if ((*files_caching).find(fi->get_name()) == (*files_caching).end()) {
      while (!b)
        b = ((*files_caching)
                 .emplace(fi->get_name(),
                          std::pair<int, char *>(requested_size, file)))
                .second;
    }
  }

  int offset = requested_size;
  int i = 0;
  requested_size = requested_size + offset > fi->_get_size()
                       ? fi->_get_size() - offset
                       : requested_size;
  Messaging *messaging;
  if (use_mercury) {
    messaging = MercuryMessaging::Get_Instance(self_ip, workers_ip, this);
  } else {
    messaging = new TcpMessaging(self_ip, workers_ip, debug_logger);
  }
  
  char buf[requested_size];
  while (requested_size > 0) {
    ssize_t r = -3;

    while (r != requested_size) {
      r = messaging->send_exchange_request(worker, fi, buf, offset,
                                           requested_size, debug_logger);
      if (r < 0) { // significa que houve algum problema no exchange request
        return;
      }
    }
    {
      boost::shared_lock<boost::shared_mutex> lock(*erase_mutex);
      b = (*files_caching).find(fi->get_name()) == (*files_caching).end();

      if (!b) { // não está nos ficheiros cached, então é preciso meter lá
        memcpy((*files_caching)[fi->get_name()].second + offset, buf,
               requested_size);
        // files_caching[fi->get_name()].first += requested_size;
        i = (*files_caching)[fi->get_name()].first.load() + requested_size;
        (*files_caching)[fi->get_name()].first.exchange(i);
      }
    }

    if (b)
      break;
    offset += requested_size;
    requested_size = requested_size + offset > fi->_get_size()
                         ? fi->_get_size() - offset
                         : requested_size;
  }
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
  // print values in metadata_container
  std::string debug_message = "metadata_container is nullptr";
  while (metadata_container == nullptr) {
    debug_write(debug_message);
  }
  FileInfo *fi = metadata_container->get_metadata(
      file); // sus -> como é que o metadata_container sabe sempre esta info?
             // não sabe e estoura...
  if (!fi) {
    debug_message = "Ficheiro" + file + " não está no metadata_container";
    debug_write(debug_message); // TODO!!!!
    if (fi->get_file_descriptor(fi->get_storage_level()) == -1) {
      debug_message = fi->get_name() + " will be read from storage."; 
      std::cerr << debug_message << std::endl;
      Status<ssize_t> read_status =
          base_read_from_storage(fi, buf, offset, size, 0,
                                 false); // TODO: fix this...
      // no DistMonarch, quando pede um ficheiro a um worker sabe com certezas
      // que o worker o tem, no HVAC isso não acontece, o worker pode ter de ir
      // buscar o ficheiro à storage. quando vai buscar à storage, tem de
      // atualizar as cenas com essa informação... portanto precisa do
      // control_handler ver linha 400 +/- do hierarchical_data_plane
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
  }
  int storage_level = fi->get_storage_level();

  std::cerr << "got file " << fi->get_name()
            << " with FD: " << fi->get_file_descriptor(storage_level)
            << std::endl;
  auto m_pread = (libc_pread_t)dlsym(RTLD_NEXT, "pread");
  ssize_t r;
  int fd;

  if (fcntl(fi->get_file_descriptor(storage_level), F_GETFD) == 0) {
    fd = fi->get_file_descriptor(storage_level);
    r = m_pread(fi->get_file_descriptor(storage_level), buf, size,
                static_cast<off_t>(offset));
    std::cerr << "pread done " << fi->get_name() << std::endl;
  } else {
    get_fs_driver(storage_level)->open_descriptor(fi, O_RDONLY, false, true);
    std::cerr << "Opened file descriptor for file " << fi->get_name()
              << std ::endl;
    fd = fi->get_file_descriptor(storage_level);
    std::cerr << "Got file descriptor: " << fd << " file " << fi->get_name()
              << std::endl;
    r = m_pread(fd, buf, size, static_cast<off_t>(offset));
    std::cerr << "Pread done " << fi->get_name() << std::endl;
    get_fs_driver(storage_level)->close_descriptor(fi, true);
    std::cerr << "Closed file descriptor " << fi->get_name() << std::endl;
  }

  if (r <= 0) {
    std::cerr << "Tried reading " << size << " from " << fi->get_name()
              << " on offset " << offset << "and read" << r << " characters."
              << std::endl;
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

bool HVACPolicy::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool HVACPolicy::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool HVACPolicy::should_store_file(std::string self_ip, FileInfo *fi) {
  bool answer = hash_ring->is_worker_responsible(fi->get_name(), self_ip);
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
    std::cerr << "File : " << fi->get_name()
              << " cache miss. Target level: " << level
              << " Actual level: " << found_level << std::endl;
  }
  return s;
}

void HVACPolicy::set_metadata_container(
    MetadataContainerService<FileInfo> *metadata_container_) {
  if (metadata_container_ == nullptr) {
    std::cerr << "metadata_container is nullptr" << std::endl;
  }
  metadata_container = metadata_container_;
}

void HVACPolicy::debug_write(const std::string &msg) {
  debug_logger->_write("[HVACPolicy, " + self_ip + "] " + msg);
}

HVACPolicy::HVACPolicy(
    std::string self_ip_, std::vector<std::string> workers_ip_,
    boost::shared_mutex *erase_mutex_,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching_,
    Logger *debug_logger_,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix_,
    int *matrix_index_, int hierarchy_size, ControlHandler *control_handler_,
    int use_mercury_) {
  self_ip = self_ip_;
  workers_ip = workers_ip_;
  erase_mutex = erase_mutex_;
  files_caching = files_caching_;
  debug_logger = debug_logger_;
  storage_hierarchical_matrix = storage_hierarchical_matrix_;
  matrix_index = matrix_index_;
  hash_ring = new ConsistentHashRing(workers_ip_);
  storage_hierarchy_size = hierarchy_size;
  control_handler = control_handler_;
  use_mercury = use_mercury_ == 1;
}