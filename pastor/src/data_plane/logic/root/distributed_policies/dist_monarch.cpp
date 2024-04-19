#include "dist_monarch.h"
#include "../../../../communication/communication.h"
#include <thread>

#define MAX_FILE_SIZE 125072862 // biggest file size in TFRecords

void DistMonarchPolicy::update(std::string worker, std::string file) {

  if (worker_files_map.find(worker) == worker_files_map.end())
    worker_files_map.insert({worker, std::vector<std::string>()});

  worker_files_map[worker].push_back(file);
}

ssize_t DistMonarchPolicy::get_data_from_other_workers(FileInfo *fi,
                                                       uint64_t offset,
                                                       size_t n, char *result) {

  for (auto worker : workers_ip) {
    if (worker != self_ip) {
      if (!worker_files_map[worker].empty() &&
          std::find(worker_files_map[worker].begin(),
                    worker_files_map[worker].end(),
                    fi->get_name()) != worker_files_map[worker].end()) {
        size_t requested_size =
            n + offset > fi->_get_size() ? fi->_get_size() - offset : n;

        ssize_t r = -3;
        int count = 0;
        while (!(r > 0) && count < 1) {

#if defined(INCLUDE_TCP)
          TcpMessaging *tcp_messaging =
              new TcpMessaging(self_ip, workers_ip, storage_hierarchical_matrix,
                               metadata_container, matrix_index);
          r = tcp_messaging->send_exchange_request(
              worker, fi, result, offset, requested_size, debug_logger);
#endif
          count++;
        }

        if (offset == 0 &&
            r == requested_size) { // lança numa thread o prefetcher para no
                                   // caso de TFRecords ir buscar o resto
                                   // dos ficheiros
          std::thread mem_prefetcher(&DistMonarchPolicy::mem_prefetcher, this,
                                     worker, result, fi, requested_size);
          mem_prefetcher.detach();
        }

        if (r > 0)
          return r;
      }
    }
  }

  return 0;
}

void DistMonarchPolicy::mem_prefetcher(std::string worker, char *result,
                                       FileInfo *fi, ssize_t requested_size) {
  char *file = new char[MAX_FILE_SIZE];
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
  while (requested_size > 0) {
    char buf[requested_size];
    ssize_t r = -3;

    while (r != requested_size) {

#if defined(INCLUDE_TCP)
      TcpMessaging *tcp_messaging =
          new TcpMessaging(self_ip, workers_ip, storage_hierarchical_matrix,
                           metadata_container, matrix_index);
      r = tcp_messaging->send_exchange_request(worker, fi, buf, offset,
                                               requested_size, debug_logger);
#endif

      if (r == -1) { // significa que houve algum problema no exchange request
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

bool DistMonarchPolicy::informs_workers_about_placements() {
  return informs_workers_about_placements_;
}

bool DistMonarchPolicy::reshapes_to_full_request() {
  return reshapes_to_full_request_;
}

bool DistMonarchPolicy::should_store_file(std::string self_ip, FileInfo *fi) {
  return true;
} // TODO: check this

DistMonarchPolicy::DistMonarchPolicy(
    boost::shared_mutex *erase_mutex,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
    std::map<std::string, std::vector<std::string>> worker_files_map,
    Logger *debug_logger) {
  erase_mutex = erase_mutex;
  files_caching = files_caching;
  worker_files_map = worker_files_map;
  debug_logger = debug_logger;
}

DistMonarchPolicy::DistMonarchPolicy(
    boost::shared_mutex *erase_mutex,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
    Logger *debug_logger) {
  erase_mutex = erase_mutex;
  files_caching = files_caching;
  worker_files_map = std::map<std::string, std::vector<std::string>>();
  debug_logger = debug_logger;
}

DistMonarchPolicy::DistMonarchPolicy(
    std::string self_ip, std::vector<std::string> workers_ip,
    boost::shared_mutex *erase_mutex,
    std::map<std::string, std::pair<std::atomic_int, char *>> *files_caching,
    Logger *debug_logger,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix,
    int *matrix_index, MetadataContainerService<FileInfo> *metadata_container) {
  self_ip = self_ip;
  workers_ip = workers_ip;
  erase_mutex = erase_mutex;
  files_caching = files_caching;
  worker_files_map = std::map<std::string, std::vector<std::string>>();
  debug_logger = debug_logger;
  storage_hierarchical_matrix = storage_hierarchical_matrix;
  matrix_index = matrix_index;
  metadata_container = metadata_container;
}