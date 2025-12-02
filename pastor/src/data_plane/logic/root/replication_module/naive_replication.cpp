#include "naive_replication.h"
#include "src/communication/mercury/mercury_messaging.h"
#include "src/communication/tcp/tcp_messaging.h"
#include "src/communication/messaging.h"
#include "src/data_plane/logic/root/storage_drivers/data_storage_driver.h"
#include <thread>

#define MAX_FILE_SIZE 262372333 // biggest file size in TFRecords

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[NaiveReplication] ") + msg)
#endif

uint64_t NaiveReplication::get_total_bytes_read() {
  return total_bytes_read.exchange(0);
}

void NaiveReplication::update(std::string worker, std::string file) {

  if (file_workers_map.find(file) == file_workers_map.end())
    file_workers_map.insert({file, std::make_pair(std::vector<std::string>(), 0)});

  if (worker == self_ip) {
    file_workers_map[file].second += 1;
  } else {
    file_workers_map[file].first.push_back(worker);
  }
}

ssize_t NaiveReplication::get_data_from_other_workers(FileInfo *fi,
                                                       uint64_t offset,
                                                       size_t n, char *result) {

  std::string chosen_worker;
  if (file_workers_map.find(fi->get_name()) == file_workers_map.end())
    return 0;
  
  if (file_workers_map[fi->get_name()].first.size() == 0)
    return 0;

  chosen_worker = worker_chooser->choose_worker_for_file(file_workers_map[fi->get_name()].first);

  size_t requested_size =
      n + offset > fi->_get_size() ? fi->_get_size() - offset : n;

  ssize_t r = -3;
  int count = 0;
  while (!(r > 0) && count < 1) {
    Messaging *messaging;
    if (use_mercury) {
      messaging = MercuryMessaging::Get_Instance(self_ip, workers_ip, this, debug_logger);
    } else {
      messaging = new TcpMessaging(self_ip, workers_ip, debug_logger);
    }
    std::string debug_message_3 = "sending exchange request: " + 
                                  fi->get_name() + " of offset " + std::to_string(offset) + 
                                  " and size " + std::to_string(requested_size) + 
                                  " to worker " + chosen_worker;
    debug_write(debug_message_3);
    r = messaging->send_exchange_request(chosen_worker, fi, result, offset,
      requested_size, debug_logger);
    count++;
  }

  if (offset == 0 &&
      r == requested_size) { // lança numa thread o prefetcher para no
                              // caso de TFRecords ir buscar o resto
                              // dos ficheiros
                              
    if (does_prefetch) {
      bool is_file_in_prefetch_map = false;
      {
      boost::unique_lock<boost::shared_mutex> lock(*erase_mutex);
      is_file_in_prefetch_map = (*files_caching).find(fi->get_name()) != (*files_caching).end();
      
      while (!is_file_in_prefetch_map) {
        is_file_in_prefetch_map = ((*files_caching)
                  .emplace(fi->get_name(),
                          std::pair<int, char *>(requested_size, new char[fi->_get_size()])))
                .second;
              }
      memcpy((*files_caching)[fi->get_name()].second, result, requested_size);
      }
    }

    char *prefetch_result = (char *) malloc(sizeof(char) * requested_size);
    memcpy(prefetch_result, result, requested_size);
    std::thread mem_prefetcher(&NaiveReplication::mem_prefetcher, this,
      chosen_worker, prefetch_result, fi, requested_size);
    mem_prefetcher.detach();

  }

  if (r > 0)
    total_bytes_read += r;
  return r;
}

void NaiveReplication::mem_prefetcher(std::string worker, char *result,
                                       FileInfo *fi, ssize_t requested_size) {

  if (!does_prefetch && !should_store_file(self_ip, fi)) {
    return;
  } 

  if (does_prefetch) {
    _debug_write("mem_prefetcher for file " + 
                  fi->get_name() + " located at worker " + worker);
  }

  /*if (should_store_file(self_ip, fi)) {
    _debug_write("Placing file " + fi->get_name() + " in NLS requested from peer");
  }*/

  File *file = new File(fi);
  /*char *file = new char[MAX_FILE_SIZE];
  if (file == NULL || file == nullptr) {
    _debug_write("Prefetcher failed to allocate space - " + strerror(errno));
    return;
  }*/

  memcpy(file->get_content(), result, requested_size);
  bool is_file_in_prefetch_map = false;

  ssize_t total_file_size = fi->_get_size();

  int i = 0;
  ssize_t offset = requested_size;
  Messaging *messaging;
  if (use_mercury) {
    messaging = MercuryMessaging::Get_Instance(self_ip, workers_ip, this, debug_logger);
  } else {
    messaging = new TcpMessaging(self_ip, workers_ip, debug_logger);
  }

  while (offset < total_file_size) {
    ssize_t r = -3;
    
    //requested_size = requested_size <= total_file_size - offset ? requested_size : total_file_size - offset;
    r = messaging->send_exchange_request(worker, fi, file->get_content() + offset, offset,
                                          total_file_size - offset, debug_logger);
    
    if (r < 0) {
      _debug_write("mem_prefetcher error in request: " + strerror(errno));
      return;
    }

    if (does_prefetch) {
      {
      boost::shared_lock<boost::shared_mutex> lock(*erase_mutex);
      is_file_in_prefetch_map = (*files_caching).find(fi->get_name()) != (*files_caching).end();
      if (is_file_in_prefetch_map) {
        _debug_write("Finished prefetching and added " + fi->get_name() + " to map");
        memcpy((*files_caching)[fi->get_name()].second + offset, file->get_content() + offset, r);
        i = (*files_caching)[fi->get_name()].first.load() + r;
        (*files_caching)[fi->get_name()].first.exchange(i);
        //(*files_caching)[fi->get_name()].second = file->get_content();
      }
      }
    }

    offset += r;
    total_bytes_read += r;
  }

  data_plane->place(file, fi->get_storage_level(), fi);
  free(result);
}

FileSystemDriver *NaiveReplication::get_fs_driver(int level) {
  auto *driver = (*storage_hierarchical_matrix)[*matrix_index][level];
  if (driver->alloc_type()) {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  }
  return (FileSystemDriver *)driver;
}

ssize_t NaiveReplication::get_file(std::string file, int offset, int size,
                                    char *buf) {
  auto *fi = metadata_container->get_metadata(file);
  auto m_pread = (libc_pread_t)dlsym(RTLD_NEXT, "pread");
  ssize_t r;
  int fd;

  if (fcntl(fi->get_file_descriptor(fi->get_storage_level()), F_GETFD) == 0) {
    fd = fi->get_file_descriptor(fi->get_storage_level());
    r = m_pread(fi->get_file_descriptor(fi->get_storage_level()), buf, size,
                static_cast<off_t>(offset));
  } else {
    auto level = fi->get_storage_level();
    get_fs_driver(level)->open_descriptor(fi, O_RDONLY, false, true);
    fd = fi->get_file_descriptor(level);
    r = m_pread(fd, buf, size, static_cast<off_t>(offset));
    get_fs_driver(level)->close_descriptor(fi, true);
  }

  if (r <= 0) {
    std::string debug_message = self_ip + " tried reading " + std::to_string(size) + " from "
    + fi->get_name() + " on offset " + std::to_string(offset) + "and read" + std::to_string(r)
    + " characters.";
    debug_write(debug_message);
  }

  return r;
}

std::vector<std::string>
NaiveReplication::get_files_that_worker_is_responsible_for(
    std::string self_ip) {
  //TODO GET FILES IN HIERARCHICAL_DATA_PLANE
  return {};
}

bool NaiveReplication::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool NaiveReplication::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool NaiveReplication::should_store_file(std::string self_ip, FileInfo *fi) {
  bool result = file_workers_map.find(fi->get_name()) == file_workers_map.end() ||
  file_workers_map[fi->get_name()].first.size() + file_workers_map[fi->get_name()].second < replication_factor;
  return result;
} 

bool NaiveReplication::performs_eviction() { return performs_eviction_; }

bool NaiveReplication::receives_updates() { return receives_updates_; }

void NaiveReplication::set_metadata_container(
    MetadataContainerService<FileInfo> *metadata_container_) {
  metadata_container = metadata_container_;
}

void NaiveReplication::debug_write(const std::string &msg) {
  debug_logger->_write("[NaiveReplication, " + self_ip + "] " + msg);
}

NaiveReplication::NaiveReplication(
    std::string self_ip_, std::vector<std::string> workers_ip_,
    boost::shared_mutex *erase_mutex_,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching_,
    Logger *debug_logger_,
    HierarchicalDataPlane *data_plane_,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix_,
    int *matrix_index_, int use_mercury_) {
  self_ip = self_ip_;
  workers_ip = workers_ip_;
  erase_mutex = erase_mutex_;
  files_caching = files_caching_;
  file_workers_map = std::map<std::string, std::pair<std::vector<std::string>, int>>();
  debug_logger = debug_logger_;
  data_plane = data_plane_;
  storage_hierarchical_matrix = storage_hierarchical_matrix_;
  matrix_index = matrix_index_;
  use_mercury = use_mercury_ == 1;
  replication_factor = atoi(std::getenv("REPLICATION_FACTOR"));
  debug_logger->_write("Replication Factor: " + std::to_string(replication_factor));

  if (random_peer) {
    worker_chooser = new ChooseRandomWorker(debug_logger_);
  } else {
    worker_chooser = new ChooseFirstWorker(debug_logger_);
  }
}