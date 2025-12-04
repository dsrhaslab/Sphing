//
// Created by dantas on 19/10/20.
//
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <mutex>
#include <sstream>

#include <boost/thread/locks.hpp>
#include <boost/thread/shared_mutex.hpp>
// #include <boost/version.hpp>

#include "src/data_plane/logic/root/replication_module/naive_replication.h"
#include "src/data_plane/logic/handlers/control_handler.h"
#include "src/data_plane/logic/metadata/strict_file_info.h"
#include "absl/strings/strip.h"
#include "hierarchical_data_plane.h"
#include "hierarchical_data_plane_builder.h"

using namespace std::chrono_literals;

#define MAX_MEM_COPY 1024 * 1024 * 8 // 1MB

#define USE_HVAC 0
#if defined(INCLUDE_MERCURY)
#define USE_MERCURY 1
#else
#define USE_MERCURY 0
#endif

boost::shared_mutex worker_files_mutex;
boost::shared_mutex erase_mutex;
std::mutex map_mutex;

HierarchicalDataPlaneBuilder *
HierarchicalDataPlane::create(int instance_id_, int world_size_,
                              int number_of_workers, int hierarchy_size)
{
  return new HierarchicalDataPlaneBuilder{instance_id_, world_size_,
                                          number_of_workers, hierarchy_size};
};

HierarchicalDataPlane::HierarchicalDataPlane(int id, int ws, int nw,
                                             int hierarchy_size)
{
  neighbours_index = 0;
  placed_samples = 0;
  instance_id = id;
  rank = -1;
  world_size = ws;
  worker_id = -1;
  num_workers = nw;
  storage_sync_timeout = 15;
  reached_stability = false;
  synchronization_thread_pool = new ctpl::thread_pool(1);
  storage_hierarchy_size = hierarchy_size;
  total_used_threads = 0;
  shared_thread_pool = false;
  debug_logger = new Logger();
  rate_limiter = new ClientWatchRateLimiter(-1);
  control_handler = nullptr;
  profiler = nullptr;
  profiling_service = nullptr;
  transparent_api = false;
  uses_large_seq_reads = false;
  epoch_size_signal = 0;
  std::cout << "HP" << std::endl
            << std::flush;
  /*std::cout << "Using Boost "
        << BOOST_VERSION / 100000     << "."  // major version
        << BOOST_VERSION / 100 % 1000 << "."  // minor version
        << BOOST_VERSION % 100                // patch level
        << std::endl;*/

  workers_ip = std::vector<std::string>();
  char *val_temp = std::getenv("WRKS_ADDRS");
  std::string s = std::string(val_temp);
  char *val = (char *)s.c_str();
  std::cout << "WRKS_ADDRS: " << val << std::endl;

  char *p = strtok(val, ",");
  while (p != NULL)
  {
    workers_ip.push_back(std::string(p));
    p = strtok(NULL, ",");
  }
  self_ip = workers_ip[atoi(std::getenv("TASK_ID"))];
  std::cout << "self_ip: " << self_ip << std::endl;
}

HierarchicalDataPlane::~HierarchicalDataPlane() { 
  std::string end_message = "Ending message: Total bytes read from other peers: " + std::to_string(distribution_policy->get_total_bytes_read()) + "\n" +
                            "Total bytes read from NLS: " + std::to_string(total_NLS_read.exchange(0)) + "\n" +
                            "Total bytes read from PFS: " + std::to_string(total_PFS_read.exchange(0)) + "\n";
  std::cout << end_message << std::endl;
  delete profiling_service; 
  delete control_handler;
}

void HierarchicalDataPlane::byte_timeout_log() {

  while (true) {
    std::this_thread::sleep_for(60s);
    std::string end_message = "[" + std::to_string(logged_times) + "] " +
                              "Total bytes read from other peers: " + std::to_string(distribution_policy->get_total_bytes_read()) + "\n" +
                              "Total bytes read from NLS: " + std::to_string(total_NLS_read.exchange(0)) + "\n" +
                              "Total bytes read from PFS: " + std::to_string(total_PFS_read.exchange(0)) + "\n";
    logged_times += 1;
    std::cout << end_message << std::endl;
  }
}

absl::string_view
HierarchicalDataPlane::decode_filename(absl::string_view full_path)
{
  return absl::StripPrefix(full_path,
                           get_driver(storage_hierarchy_size - 1)->prefix());
}

// Init is only called on open. This assumes that the pread and close always
// precede the open syscall and are executed by the same calling thread.

FILE* HierarchicalDataPlane::fopen(const char *path, const char *mode) {
  std::string s_path(path);
  auto filename = decode_filename(s_path);

  // open is not directed to a file in source dir

  if (filename.length() == s_path.length())
  {
    FILE *stream = get_fs_driver(storage_hierarchy_size - 1)
                 ->passthrough_lib_fopen(path, mode);
    
    debug_write("Stray fopen(" + std::string(path) + ", " + std::string(mode) + ") = " +
                std::to_string((long) stream) + ". PID =  " + std::to_string(getpid()));
    
    // always assumes that the last level is file system
    return stream;
  }
  else
  {
    absl::call_once(once_, [this]()
                    { metadata_init(); });
    auto *fi = metadata_container->get_metadata(filename.data());
    int storage_level = fi->get_storage_level();
    FILE *stream;
    bool has_opened = true;
    if (fi->has_shareable_file_descriptors())
    {
      has_opened =
          get_fs_driver(storage_level)
              ->fopen_stream(fi, mode) == 1;
      stream = fi->get_file_stream(storage_level);
    }
    else
    {
      stream = get_fs_driver(storage_level)
                   ->passthrough_lib_fopen(path, mode);
    }
    metadata_container->store_stream(stream, fi);
    
    /*debug_write("fopen(" + std::string(path) +
                ") = " + std::to_string((long) stream) +
                ". PID =  " + std::to_string(getpid()));*/

    return stream;
  }
}

FILE *HierarchicalDataPlane::fdopen(int fd, const char *mode) {
  auto *fi = metadata_container->get_metadata_from_fildes(fd);

  // open is not directed to a file in source dir

  if (fi == nullptr)
  {
    FILE *stream = get_fs_driver(storage_hierarchy_size - 1)
                 ->passthrough_lib_fdopen(fd, mode);
    
    debug_write("Stray fdopen(" + std::to_string(fd) + ", " + std::string(mode) + ") = " +
                std::to_string((long) stream) + ". PID =  " + std::to_string(getpid()));
    
    // always assumes that the last level is file system
    return stream;
  }
  else
  {
    absl::call_once(once_, [this]()
                    { metadata_init(); });
    std::string s_path(fi->get_name());
    auto filename = decode_filename(s_path);
    int storage_level = fi->get_storage_level();
    FILE *stream;
    bool has_opened = true;
    if (fi->has_shareable_file_descriptors())
    {
      has_opened =
          get_fs_driver(storage_level)
              ->fopen_stream(fi, mode) == 1;
      stream = fi->get_file_stream(storage_level);
    }
    else
    {
      stream = get_fs_driver(storage_level)
                   ->passthrough_lib_fdopen(fd, mode);
    }
    metadata_container->store_stream(stream, fi);
    
    debug_write("fdopen(" + std::to_string(fd) +
                ") = " + std::to_string((long) stream) +
                ". PID =  " + std::to_string(getpid()));

    return stream;
  }
}

FILE *HierarchicalDataPlane::freopen(const char *path, const char * mode, FILE *stream) {
  debug_write("FREOPEN CAPTURED! path: " + std::string(path) + " mode: " + std::string(mode) + " stream: " + std::to_string((long) stream));
}


int HierarchicalDataPlane::open(const char *pathname, int flags, mode_t mode,
                                bool _64_option)
{
  std::string s_pathname(pathname);
  auto filename = decode_filename(s_pathname);

  // open is not directed to a file in source dir

  if (filename.length() == s_pathname.length())
  {
    int fd = get_fs_driver(storage_hierarchy_size - 1)
                 ->passthrough_lib_open(pathname, flags, mode, _64_option);
    {
      if (_64_option)
      {
        debug_write("Stray open64_variadic(" + std::string(pathname) + ") = " +
                    std::to_string(fd) + ". PID =  " + std::to_string(getpid()));
      }
      else
      {
        debug_write("Stray open_variadic(" + std::string(pathname) + ") = " +
                    std::to_string(fd) + ". PID =  " + std::to_string(getpid()));
      }
    }
    // always assumes that the last level is file system
    return fd;
  }
  else
  {
    absl::call_once(once_, [this]()
                    { metadata_init(); });
    auto *fi = metadata_container->get_metadata(filename.data());
    int storage_level = fi->get_storage_level();
    int fildes;
    bool has_opened = true;
    if (fi->has_shareable_file_descriptors())
    {
      has_opened =
          get_fs_driver(storage_level)
              ->open_descriptor(fi, flags, mode, _64_option, true) == 1;
      fildes = fi->get_file_descriptor(storage_level);
    }
    else
    {
      fildes = get_fs_driver(storage_level)
                   ->passthrough_lib_open(pathname, flags, mode, _64_option);
    }
    metadata_container->store_fildes(fildes, fi);
    {
      if (_64_option)
      {
        debug_write("open64_variadic(" + std::string(pathname) +
                    ") = " + std::to_string(fildes) +
                    ". PID =  " + std::to_string(getpid()));
      }
      else
      {
        debug_write("open_variadic(" + std::string(pathname) +
                    ") = " + std::to_string(fildes) +
                    ". PID =  " + std::to_string(getpid()));
      }
    }

    if (profiler && has_opened)
    {
      profiler->submit_client_metadata_request("open", storage_level);
    }

    return fildes;
  }
}

int HierarchicalDataPlane::open(const char *pathname, int flags,
                                bool _64_option)
{
  std::string s_pathname(pathname);
  auto filename = decode_filename(s_pathname);
  // open is not directed to a file in source dir
  if (filename.length() == s_pathname.length())
  {
    int fd = get_fs_driver(storage_hierarchy_size - 1)
                 ->passthrough_lib_open(pathname, flags, _64_option);
    {
      if (_64_option)
      {
        debug_write("Stray open64(" + std::string(pathname) + ") = " +
                    std::to_string(fd) + ". PID =  " + std::to_string(getpid()));
      }
      else
      {
        debug_write("Stray open(" + std::string(pathname) + ") = " +
                    std::to_string(fd) + ". PID =  " + std::to_string(getpid()));
      }
    }
    // always assumes that the last level is file system
    return fd;
  }
  else
  {
    absl::call_once(once_, [this]()
                    { metadata_init(); });
    auto *fi = metadata_container->get_metadata(filename.data());
    int storage_level = fi->get_storage_level();
    int fildes;
    bool has_opened = true;
    if (fi->has_shareable_file_descriptors())
    {
      has_opened = get_fs_driver(storage_level)
                       ->open_descriptor(fi, flags, _64_option, true) == 1;
      fildes = fi->get_file_descriptor(storage_level);
    }
    else
    {
      fildes = get_fs_driver(storage_level)
                   ->passthrough_lib_open(pathname, flags, _64_option);
    }

    if (fildes == -1) { 
      debug_write("ERROR in opening fildes for file " + std::string(pathname) + 
        ": " + strerror(errno));
      return fildes;
    }

    metadata_container->store_fildes(fildes, fi);
    {
      if (_64_option)
      {
        debug_write("open64(" + std::string(pathname) +
                    ") = " + std::to_string(fildes) +
                    ". PID =  " + std::to_string(getpid()));
      }
      else
      {
        debug_write("open(" + std::string(pathname) +
                    ") = " + std::to_string(fildes) +
                    ". PID =  " + std::to_string(getpid()));
      }
    }

    if (profiler && has_opened)
    {
      profiler->submit_client_metadata_request("open", storage_level);
    }

    return fildes;
  }
}

int HierarchicalDataPlane::openat(int dirfd, const char *path, int flags, mode_t mode) {
  debug_write("OPENAT VARIADIC CAPTURED! dirfd: " + std::to_string(dirfd) + " path: " + std::string(path) + " flags: " + std::to_string(flags) + " mode: " + std::to_string(mode));
}

int HierarchicalDataPlane::openat(int dirfd, const char *path, int flags) {
  debug_write("OPENAT CAPTURED! dirfd: " + std::to_string(dirfd) + " path: " + std::string(path) + " flags: " + std::to_string(flags));
}

int HierarchicalDataPlane::fclose(FILE *stream) {
  // close to a file not in source dir
  FileInfo *fi = nullptr;
  if (is_training)
  {
    fi = metadata_container->remove_stream(stream);
  }
  if (!fi)
  {
    int res = get_fs_driver(storage_hierarchy_size - 1)
                  ->passthrough_lib_fclose(stream);

    debug_write("Stray fclose(" + std::to_string((long) stream) + ") = " +
                std::to_string(res) + ". PID =  " + std::to_string(getpid()));
    return res;
  }

  debug_write("fclose(" + std::to_string((long) stream) + " = " + fi->get_name() + ") = " + std::to_string(0) +
              ". PID =  " + std::to_string(getpid()));

  fi->set_offset(0);

  // Close all open streams for this file.
  if (fi->has_shareable_file_descriptors())
  {
    for (int i = 0; i < storage_hierarchy_size; i++)
    {
      if (is_file_system(i))
      {
        int has_closed = get_fs_driver(i)->fclose_stream(fi, true) == 1;
        if (profiler && has_closed)
        {
          profiler->submit_client_metadata_request("fclose", i);
        }
      }
    }
  }
  else
  {
    // current storage level has to be the same as the one in the open (small
    // files).
    get_fs_driver(fi->get_storage_level())->passthrough_lib_fclose(stream);
    if (profiler)
    {
      profiler->submit_client_metadata_request("fclose",
                                               fi->get_storage_level());
    }
  }

  {
    boost::unique_lock<boost::shared_mutex> lock_map(erase_mutex);
    if ((files_caching.find(fi->get_name()) != files_caching.end()))
    {
      debug_write("Remove file " + fi->get_name() + " from prefetch map.");
      delete[] files_caching[fi->get_name()].second;
      int x = files_caching.erase(fi->get_name());
    }
  }

  return 0;
};

int HierarchicalDataPlane::close(int fildes)
{
  // close to a file not in source dir
  FileInfo *fi = nullptr;
  if (is_training)
  {
    fi = metadata_container->remove_fildes(fildes);
  }
  if (!fi)
  {
    int res = get_fs_driver(storage_hierarchy_size - 1)
                  ->passthrough_lib_close(fildes);

    debug_write("Stray close(" + std::to_string(fildes) + ") = " +
                std::to_string(res) + ". PID =  " + std::to_string(getpid()));
    return res;
  }

  debug_write("close(" + std::to_string(fildes) + " = " + fi->get_name() + ") = " + std::to_string(0) +
              ". PID =  " + std::to_string(getpid()));

  // Close all open fd for this file.
  if (fi->has_shareable_file_descriptors())
  {
    for (int i = 0; i < storage_hierarchy_size; i++)
    {
      if (is_file_system(i))
      {
        int has_closed = get_fs_driver(i)->close_descriptor(fi, true) == 1;
        if (profiler && has_closed)
        {
          profiler->submit_client_metadata_request("close", i);
        }
      }
    }
  }
  else
  {
    // current storage level has to be the same as the one in the open (small
    // files).
    get_fs_driver(fi->get_storage_level())->passthrough_lib_close(fildes);
    if (profiler)
    {
      profiler->submit_client_metadata_request("close",
                                               fi->get_storage_level());
    }
  }

  {
    boost::unique_lock<boost::shared_mutex> lock_map(erase_mutex);
    if ((files_caching.find(fi->get_name()) != files_caching.end()))
    {
      debug_write("Remove file " + fi->get_name() + " from prefetch map.");
      delete[] files_caching[fi->get_name()].second;
      int x = files_caching.erase(fi->get_name());
    }
  }

  return 0;
}

ssize_t HierarchicalDataPlane::read(const std::string &filename, char *result,
                                    uint64_t offset, size_t n)
{
  auto *fi = metadata_container->get_metadata(filename);
  return inner_read(fi, result, offset, n, false);
}

ssize_t HierarchicalDataPlane::read_from_id(int file_id, char *result,
                                            uint64_t offset, size_t n)
{
  auto *fi = metadata_container->get_metadata(file_id);
  return inner_read(fi, result, offset, n, false);
}

ssize_t HierarchicalDataPlane::read_from_id(int file_id, char *result)
{
  auto *fi = metadata_container->get_metadata(file_id);
  return inner_read(fi, result, 0, fi->_get_size(), false);
}

ssize_t HierarchicalDataPlane::read(int fildes, char *result, size_t nbyte)
{

  //Lucena: this was made to be used by Pytorch and fread derives from this! Careful
  auto *fi = metadata_container->get_metadata_from_fildes(fildes);
  if (!fi)
  {
    debug_write("Stray read(" + std::to_string(fildes) + ", ..., " +
                std::to_string(nbyte) + ") " + 
                " From Lustre . PID = " + std::to_string(getpid()));
    return get_fs_driver(storage_hierarchy_size - 1)
        ->passthrough_lib_read(fildes, result, nbyte);
  } else {
    int storage_level = fi->get_storage_level();
    debug_write("read(" + std::to_string(fildes) + " = " + fi->get_name() + ", ..., " +
                std::to_string(nbyte) + ") " +
                " From: " + std::to_string(storage_level) +
                " . PID = " + std::to_string(getpid()));
    
    uint64_t offset = inner_read(fi, result, fi->get_offset(), nbyte, false);
    fi->add_offset(offset);
    return offset;
  }
}
 
size_t HierarchicalDataPlane::fread(char *ptr, size_t size, size_t n, FILE *stream) {
  auto *fi = metadata_container->get_metadata_from_stream(stream);
  if (!fi)
  {
    debug_write("Stray fread(" + std::to_string((long) stream) + ", ..., " +
                std::to_string(size) + ", " + std::to_string(n) + ") " + 
                " From Lustre . PID = " + std::to_string(getpid()));
    return get_fs_driver(storage_hierarchy_size - 1)
        ->passthrough_lib_fread(ptr, size, n, stream);
  } else {
    int storage_level = fi->get_storage_level();
    debug_write("fread(" + std::to_string((long) stream) + " = " + fi->get_name() + ", ..., " +
                std::to_string(size) + ", " + std::to_string(n) + ") " + 
                " From: " + std::to_string(storage_level) +
                " . PID = " + std::to_string(getpid()));
    
    size_t offset = inner_fread(fi, ptr, fi->get_offset(), size, n);
    fi->add_offset(offset);
    return offset;
  }
}

size_t HierarchicalDataPlane::fwrite(const char *ptr, size_t size, size_t n, FILE *stream) {
  debug_write("FWRITE CAPTURED! ptr: " + std::to_string((long) ptr) + " size: " + std::to_string(size) + " n: " + std::to_string(n) + " stream: " + std::to_string((long) stream));  
}

ssize_t HierarchicalDataPlane::pread(int fildes, char *result, size_t nbyte,
                                     uint64_t offset, bool _64_option)
{
  auto *fi = metadata_container->get_metadata_from_fildes(fildes);
  if (!fi)
  {
    {
      if (_64_option)
      {
        debug_write("Stray pread64(" + std::to_string(fildes) + ", ..., " +
                    std::to_string(nbyte) + ", " + std::to_string(offset) +
                    ")" + " From Lustre . PID = " + std::to_string(getpid()));
      }
      else
      {
        debug_write("Stray pread(" + std::to_string(fildes) + ", ..., " +
                    std::to_string(nbyte) + ", " + std::to_string(offset) +
                    ")" + " From Lustre . PID = " + std::to_string(getpid()));
      }
    }
    return get_fs_driver(storage_hierarchy_size - 1)
        ->passthrough_lib_pread(fildes, result, nbyte, offset, _64_option);
  }
  {
    int storage_level = fi->get_storage_level();
    if (_64_option)
    {
      debug_write("pread64(" + std::to_string(fildes) + " = " + fi->get_name() + ", ..., " +
                  std::to_string(nbyte) + ", " + std::to_string(offset) + ")" +
                  " From: " + std::to_string(storage_level) +
                  " . PID = " + std::to_string(getpid()));
    }
    else
    {
      debug_write("pread(" + std::to_string(fildes) + " = " + fi->get_name() + ", ..., " +
                  std::to_string(nbyte) + ", " + std::to_string(offset) + ")" +
                  " From: " + std::to_string(storage_level) +
                  " . PID = " + std::to_string(getpid()));
    }
  }
  return inner_read(fi, result, offset, nbyte, _64_option);
}

size_t HierarchicalDataPlane::inner_fread(FileInfo *fi, char *result, uint64_t offset,
                                    size_t size, size_t n)
{
  size_t bytes_size = 0;
  if (profiler)
  {
    TimeSubmission ts;
    ts.set_start();
    bytes_size = base_read(fi, result, offset, size, n);
    ts.set_end();
    profiler->submit_client_read_time(ts);
    if (metadata_container->is_train_file(fi->get_name()))
    {
      check_epoch_finish(bytes_size);
    }
  }
  else
  {
    bytes_size = base_fread(fi, result, offset, size, n);
  }
  return bytes_size;
}

ssize_t HierarchicalDataPlane::inner_read(FileInfo *fi, char *result, uint64_t offset,
                                    size_t n, bool _64_option)
{
  ssize_t bytes_size = 0;
  if (profiler)
  {
    TimeSubmission ts;
    ts.set_start();
    bytes_size = base_read(fi, result, offset, n, _64_option);
    ts.set_end();
    profiler->submit_client_read_time(ts);
    if (metadata_container->is_train_file(fi->get_name()))
    {
      check_epoch_finish(bytes_size);
    }
  }
  else
  {
    bytes_size = base_read(fi, result, offset, n, _64_option);
  }
  return bytes_size;
}

void HierarchicalDataPlane::place(File *f, int storage_level, FileInfo *fi) {

  if (control_handler->check_placement_validity(dynamic_cast<PlacedFileInfo *>(fi)) && 
      distribution_policy->should_store_file(self_ip, fi)) {
    
    //data_plane_->get_fs_driver(storage_level)->open_descriptor(fi, O_RDWR, false, false);

    control_handler->place(f);
  }
}

size_t HierarchicalDataPlane::base_fread(FileInfo *fi, char *result,
                                         uint64_t offset, size_t size,
                                         size_t n)
{

  if (offset >= fi->_get_size())
  {
    std::string debug_message = self_ip + ": Tried to read from offset: " + std::to_string(offset) +
                                " which goes beyond file size: " +
                                std::to_string(fi->_get_size()) + " name: " + fi->get_name();
    debug_write(debug_message);
    // std::cerr << debug_message << std::endl;
    return 0;
  }

  // it's crucial that we always use this storage_level "snapshot" since it can
  // be changes in parallel
  int storage_level = fi->get_storage_level();
  size_t requested_size =
      size + offset > fi->_get_size() ? fi->_get_size() - offset : size;

  /**
   * Lucena: Don't Understand what this block of code is supposed to do and when
   * The files are always being read from the local storage because it doesn't enter here?
   * It looks like it is testing if the storage_level of the file is the last one...?
   * Only checks if the file is in the PFS and not cached by this node
   * It looks like the level of the file is not updated when added to another node.
   * Works by not changing the level when in another node, so checks prefetch.
   **/

   bool found;
   if (distribution_policy->does_prefetch) {
    {
      boost::shared_lock<boost::shared_mutex> lock(erase_mutex);

      found = files_caching.find(fi->get_name()) != files_caching.end();
      if (found && files_caching[fi->get_name()].first > offset)
      {
        memcpy(result, files_caching[fi->get_name()].second + offset,
                requested_size);
        
        std::string debug_message = "Found file " + fi->get_name() + 
          " in prefetch map. Offset: " + std::to_string(offset) + "; first: " + 
          std::to_string(files_caching[fi->get_name()].first);
        debug_write(debug_message);

        return requested_size;
      } else if (found) {
        std::string debug_message = "Found but not returned file " + fi->get_name() + 
          " in prefetch map. Offset: " + std::to_string(offset) + "; first: " +       
          std::to_string(files_caching[fi->get_name()].first);  
      }
    }
   }

  if (storage_level == storage_hierarchical_matrix[matrix_index].size() - 1)
  {
    ssize_t r = distribution_policy->get_data_from_other_workers(
        fi, offset, size*n, result);
    if (r > 0)
      return r;
  }
  // TODO: when using with cache, the
  // condition must be:
  // if(from_worker_responsibility)
  /* Lucena: Disagree: if the file is cached in a higher tier, the node has already cached it */

  std::string debug_message = "Reading from level " +
                              std::to_string(storage_level) +
                              " file " + fi->get_name() +
                              " with offset: " + std::to_string(offset) +
                              " with size: " + std::to_string(requested_size) +
                              " and number: " + std::to_string(n);
  debug_write(debug_message);

  // std::cout << debug_message << std::endl;

  // Open check phase
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level))
  {
    check_fopen_phase(fi, storage_level);
  }
  Status<size_t> read_status = fread_from_storage(
      fi, result, offset, requested_size, n, storage_level);
  // Started reading must be called after read so that the first read opens de
  // file if fs driver.

  if (read_status.state == SUCCESS || read_status.state == MISS)
  {
    /*debug_message = "Finished reading from level " + std::to_string(storage_level) +
                  " file " + fi->get_name() + " with offset: " + std::to_string(offset) +
                  " and returned size " + std::to_string(read_status.return_value);
    debug_write(debug_message);*/

    auto *f = new File(fi, offset, read_status.return_value);
    if (f->is_full_read()) // Lucena: This is tested twice in the same flow without change
    {
      memcpy(f->get_content(), result, read_status.return_value);
    }
    place(f, storage_level, fi);
    //get_fs_driver(storage_level)->fopen_stream(fi, "a+");
    //get_fs_driver(storage_level)->close_descriptor(fi, true);

  } else {
    debug_message = "Failed reading file " + fi->get_name() + " with offset: " + std::to_string(offset) +
                  " returned size " + std::to_string(read_status.return_value) + " returned message " +
                  std::to_string(read_status.state);
    debug_write(debug_message);
    
  }
  // TODO this mechanism needs to be added with prefetch + relaxed read
  // Close check phase. Transparent uses the close method for this.
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level))
  {
    check_fclose_phase(fi, requested_size, n, offset, storage_level);
  }
  return read_status.return_value;
}

// TODO needs to call a new read from fs to deal with
// !has_shared_file_descriptor that accepts the fd.
// TODO break this function in two (transparent and non-transparent)
// TODO: MODULAR -> eu acho que isto faz cenas
ssize_t HierarchicalDataPlane::base_read(FileInfo *fi, char *result,
                                         uint64_t offset, size_t n,
                                         bool _64_option)
{

  if (offset >= fi->_get_size())
  {
    std::string debug_message = self_ip + ": Tried to read from offset: " + std::to_string(offset) +
                                " which goes beyond file size: " +
                                std::to_string(fi->_get_size()) + " name: " + fi->get_name();
    debug_write(debug_message);
    // std::cerr << debug_message << std::endl;
    return 0;
  }

  // it's crucial that we always use this storage_level "snapshot" since it can
  // be changes in parallel
  int storage_level = fi->get_storage_level();
  size_t requested_size =
      n + offset > fi->_get_size() ? fi->_get_size() - offset : n;

  /**
   * Lucena: Don't Understand what this block of code is supposed to do and when
   * The files are always being read from the local storage because it doesn't enter here?
   * It looks like it is testing if the storage_level of the file is the last one...?
   * Only checks if the file is in the PFS and not cached by this node
   * It looks like the level of the file is not updated when added to another node.
   * Works by not changing the level when in another node, so checks prefetch.
   **/

   bool found;
   {
     boost::shared_lock<boost::shared_mutex> lock(erase_mutex);

     found = files_caching.find(fi->get_name()) != files_caching.end();
     if (found && files_caching[fi->get_name()].first > offset)
     {
       memcpy(result, files_caching[fi->get_name()].second + offset,
              requested_size);
       
       std::string debug_message = "Found file " + fi->get_name() + 
         " in prefetch map. Offset: " + std::to_string(offset) + "; first: " + 
         std::to_string(files_caching[fi->get_name()].first);
       debug_write(debug_message);

       return requested_size;
     } else if (found) {
       std::string debug_message = "Found but not returned file " + fi->get_name() + 
         " in prefetch map. Offset: " + std::to_string(offset) + "; first: " +       
         std::to_string(files_caching[fi->get_name()].first);  
     }
   }

  if (storage_level == storage_hierarchical_matrix[matrix_index].size() - 1)
  {
    ssize_t r = distribution_policy->get_data_from_other_workers(
        fi, offset, n, result);
    if (r > 0)
      return r;
  }
  // TODO: when using with cache, the
  // condition must be:
  // if(from_worker_responsibility)
  /* Lucena: Disagree: if the file is cached in a higher tier, the node has already cached it */

  std::string debug_message = "Reading from level " +
                              std::to_string(storage_level) +
                              " file " + fi->get_name() +
                              " with offset: " + std::to_string(offset) +
                              " and size: " + std::to_string(requested_size);
  debug_write(debug_message);

  // std::cout << debug_message << std::endl;

  // Open check phase
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level))
  {
    check_open_phase(fi, storage_level);
  }
  Status<ssize_t> read_status = read_from_storage(
      true, fi, result, offset, requested_size, storage_level, _64_option);
  // Started reading must be called after read so that the first read opens de
  // file if fs driver.

  if (read_status.state == SUCCESS)
  {
    debug_message = "Finished reading from level " + std::to_string(storage_level) +
                  " file " + fi->get_name() + " with offset: " + std::to_string(offset) +
                  " and returned size " + std::to_string(read_status.return_value);
    debug_write(debug_message);

    auto *f = new File(fi, offset, read_status.return_value);
    if (f->is_full_read()) // Lucena: This is tested twice in the same flow without change
    {
      memcpy(f->get_content(), result, read_status.return_value);
    }
    place(f, storage_level, fi);

  } else {
    debug_message = "Failed reading file " + fi->get_name() + " with offset: " + std::to_string(offset) +
                  " returned size " + std::to_string(read_status.return_value) + " returned message " +
                  std::to_string(read_status.state);
    debug_write(debug_message);
    
  }
  // TODO this mechanism needs to be added with prefetch + relaxed read
  // Close check phase. Transparent uses the close method for this.
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level))
  {
    check_close_phase(fi, requested_size, offset, storage_level);
  }
  return read_status.return_value;
}

/*ssize_t HierarchicalDataPlane::base_read(FileInfo *fi, char *result,
                                         uint64_t offset, size_t n,
                                         bool _64_option) {
  if (offset >= fi->_get_size()) {

      debug_write("Tried to read from offset: " + std::to_string(offset) +
                  " which goes beyond file size: " +
                  std::to_string(fi->_get_size()) + " name: " + fi->get_name());
    return 0;
  }

  // it's crucial that we always use this storage_level "snapshot" since it can
  // be changes in parallel
  int storage_level = fi->get_storage_level();
  size_t requested_size =
      n + offset > fi->_get_size() ? fi->_get_size() - offset : n;
  if (storage_level == storage_hierarchical_matrix[matrix_index].size() - 1) {
    bool found = false;
    {
      boost::shared_lock<boost::shared_mutex> lock(erase_mutex);

      found = files_caching.find(fi->get_name()) != files_caching.end() &&
              files_caching[fi->get_name()].first > offset;
      if (found) {
        memcpy(result, files_caching[fi->get_name()].second + offset,
               requested_size);
        return requested_size;
      }
    }
    if (!found) {
      ssize_t r = distribution_policy->get_data_from_other_workers(fi, offset,
                                                                   n, result);
      if (r > 0) {
        return r;
      }
    }
  }


    debug_write("client reading from level " + std::to_string(storage_level) +
                " file " + fi->get_name() +
                " with offset: " + std::to_string(offset) +
                " and size: " + std::to_string(requested_size));

  std::cout << "client reading from level " << storage_level << " file "
            << fi->get_name() << " with offset: " << offset
            << " and size: " << requested_size << std::endl;

  // Open check phase
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level)) {
    check_open_phase(fi, storage_level);
  }
  Status<ssize_t> read_status = read_from_storage(
      true, fi, result, offset, requested_size, storage_level, _64_option);
  // Started reading must be called after read so that the first read opens de
  // file if fs driver.

  if (read_status.state == SUCCESS) {
    // MODULAR: for HVAC, if it cannot be placed, then an eviction is made to
    // free space
    if (control_handler->check_placement_validity(
            dynamic_cast<PlacedFileInfo *>(fi))) {
      std::cout << "valid placement" << std::endl;
      auto *f = new File(fi, offset, requested_size);
      if (f->is_full_read()) {
        memcpy(f->get_content(), result, requested_size);
      }
      get_fs_driver(storage_level)->open_descriptor(fi, O_RDWR, false, false);

      control_handler->place(f);
    }
  } /*
 EVICTION MUST NOT BE DONE HERE
 else if (distribution_policy->performs_eviction()) {

   while (!control_handler->check_placement_validity(
       dynamic_cast<PlacedFileInfo *>(fi))) {
     auto fe_name = get_random_stored_file();

     if (fe_name != "") {
       auto *fe = new File(metadata_container->get_metadata(fe_name));
       auto fe_info = fe->get_info();
       control_handler->evict(
           new StrictFileInfo(fe_info->get_name(), fe_info->_get_size(),
                              fe_info->get_storage_level(), false));
     } else { // no more files to evict and there is not enough space to
              // store the file -> isn't this a problem?
       std::cout << "There is no file to evict. Exiting..." << std::endl;
       exit(1);
     }
   }

   auto *f = new File(fi, offset, requested_size);
   if (f->is_full_read()) {
     memcpy(f->get_content(), result, requested_size);
   }
   get_fs_driver(storage_level)->open_descriptor(fi, O_RDWR, false, false);

   control_handler->place(f);
 }
}
  // TODO this mechanism needs to be added with prefetch + relaxed read
  // Close check phase. Transparent uses the close method for this.
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level)) {
    check_close_phase(fi, requested_size, offset, storage_level);
  }
  return read_status.return_value;
}
*/
void HierarchicalDataPlane::evict_random_file()
{
  auto fe_name = get_random_stored_file();

  if (fe_name.has_value())
  {
    auto *fe = new File(metadata_container->get_metadata(fe_name.value()));
    auto fe_info = fe->get_info();
    control_handler->evict(
        new StrictFileInfo(fe_info->get_name(), fe_info->_get_size(),
                           fe_info->get_storage_level(), false));
  }
  else
  { // no more files to evict and there is not enough space to
    // store the file -> isn't this a problem?
    std::cout << "There is no file to evict. Exiting..." << std::endl;
    exit(1);
  }
}

std::optional<std::string> HierarchicalDataPlane::get_random_stored_file()
{
  auto worker_files =
      distribution_policy->get_files_that_worker_is_responsible_for(self_ip);
  if (worker_files.empty())
  {
    return {};
  }
  int random_index = rand() % worker_files.size();
  auto file_name = worker_files[random_index];
  auto fi = metadata_container->get_metadata(file_name);
  while (fcntl(fi->get_file_descriptor(fi->get_storage_level()), F_GETFD) !=
         0)
  {
    worker_files.erase(worker_files.begin() + random_index);
    if (worker_files.empty())
    {
      return {};
    }
    random_index = rand() % worker_files.size();
    file_name = worker_files[random_index];
    fi = metadata_container->get_metadata(file_name);
  }

  return file_name;
}

void HierarchicalDataPlane::check_fopen_phase(FileInfo *fi, int storage_level)
{
  // when using large sequential reads on intrusive open is called once.
  bool has_opened = true;
  if (uses_large_seq_reads)
  {
    if (fi->get_file_stream(storage_level) == nullptr)
    {
      has_opened = get_fs_driver(storage_level)
                       ->fopen_stream(fi, "r") == 1;
      if (profiler && has_opened)
      {
        profiler->submit_client_metadata_request("fopen", storage_level);
      }
    }
  }
  // When large sequential is not present each client needs to signal the open
  // to avoid close.
  // TODO if this mode is true then eviction cannot be made only when we reach
  // EOF
  else
  {
    has_opened = get_fs_driver(storage_level)
                     ->fopen_stream(fi, "r") == 1;
    if (profiler && has_opened)
    {
      profiler->submit_client_metadata_request("fopen", storage_level);
    }
  }
}

void HierarchicalDataPlane::check_open_phase(FileInfo *fi, int storage_level)
{
  // when using large sequential reads on intrusive open is called once.
  bool has_opened = true;
  if (uses_large_seq_reads)
  {
    if (fi->get_file_descriptor(storage_level) == -1)
    {
      has_opened = get_fs_driver(storage_level)
                       ->open_descriptor(fi, O_RDONLY, false, true) == 1;
      if (profiler && has_opened)
      {
        profiler->submit_client_metadata_request("open", storage_level);
      }
    }
  }
  // When large sequential is not present each client needs to signal the open
  // to avoid close.
  // TODO if this mode is true then eviction cannot be made only when we reach
  // EOF
  else
  {
    has_opened = get_fs_driver(storage_level)
                     ->open_descriptor(fi, O_RDONLY, false, true) == 1;
    if (profiler && has_opened)
    {
      profiler->submit_client_metadata_request("open", storage_level);
    }
  }
}

void HierarchicalDataPlane::check_fclose_phase(FileInfo *fi,
                                              size_t requested_size,
                                              size_t n,
                                              uint64_t offset,
                                              int storage_level)
{
  bool has_closed = true;
  if (offset + requested_size >= fi->_get_size() &&
      is_file_system(storage_level))
  {
    has_closed = get_fs_driver(storage_level)->fclose_stream(fi, true) == 1;

    if (profiler && has_closed)
    {
      profiler->submit_client_metadata_request("fclose", storage_level);
    }
  }
  if (fi->storage_changed())
  {
    // To prevent close without open
    if (fi->get_file_descriptor(fi->get_last_storage_read()) != -1)
    {
      has_closed = get_fs_driver(fi->get_last_storage_read())
                       ->fclose_stream(fi, true) == 1;

      if (profiler && has_closed)
      {
        profiler->submit_client_metadata_request("fclose",
                                                 fi->get_last_storage_read());
      }
    }
    fi->update_last_storage_read();
  }
}

// TODO check this!!
void HierarchicalDataPlane::check_close_phase(FileInfo *fi,
                                              size_t requested_size,
                                              uint64_t offset,
                                              int storage_level)
{
  bool has_closed = true;
  if (offset + requested_size >= fi->_get_size() &&
      is_file_system(storage_level))
  {
    has_closed = get_fs_driver(storage_level)->close_descriptor(fi, true) == 1;

    if (profiler && has_closed)
    {
      profiler->submit_client_metadata_request("close", storage_level);
    }
  }
  if (fi->storage_changed())
  {
    // To prevent close without open
    if (fi->get_file_descriptor(fi->get_last_storage_read()) != -1)
    {
      has_closed = get_fs_driver(fi->get_last_storage_read())
                       ->close_descriptor(fi, true) == 1;

      if (profiler && has_closed)
      {
        profiler->submit_client_metadata_request("close",
                                                 fi->get_last_storage_read());
      }
    }
    fi->update_last_storage_read();
  }
}

Status<size_t> HierarchicalDataPlane::fread_from_storage(File *f, int level)
{
  return fread_from_storage(f->get_info(), f->get_content(),
                           f->get_offset(), f->get_requested_size(), 1, level);
}

Status<size_t>
HierarchicalDataPlane::fread_from_storage(FileInfo *fi, char *result, uint64_t offset,
                                         size_t size, size_t n, int level)
{
  Status<size_t> s = NOT_FOUND;
  if (profiler)
  {
    StatSubmission ss;
    ss.set_start();
    s = base_fread_from_storage(fi, result, offset, size, n, level);
    ss.set_end();
    ss.set_n_bytes(n);
  }
  else
  {
    s = base_fread_from_storage(fi, result, offset, size, n, level);
  }
  return s;
}

Status<ssize_t> HierarchicalDataPlane::read_from_storage(bool client_req,
                                                         File *f, int level)
{
  return read_from_storage(client_req, f->get_info(), f->get_content(),
                           f->get_offset(), f->get_requested_size(), level,
                           false);
}

Status<ssize_t>
HierarchicalDataPlane::read_from_storage(bool client_req, FileInfo *fi,
                                         char *result, uint64_t offset,
                                         size_t n, int level, bool _64_option)
{
  Status<ssize_t> s = NOT_FOUND;
  if (profiler)
  {
    StatSubmission ss;
    ss.set_start();
    s = base_read_from_storage(fi, result, offset, n, level, _64_option);
    ss.set_end();
    ss.set_n_bytes(n);
    if (client_req)
    {
      profiler->submit_storage_client_read(ss, level);
    }
    else
    {
      profiler->submit_storage_background_read(ss, level);
    }
  }
  else
  {
    s = base_read_from_storage(fi, result, offset, n, level, _64_option);
  }
  return s;
}

Status<size_t>
HierarchicalDataPlane::base_fread_from_storage(FileInfo *fi, char *result,
                                         uint64_t offset, size_t size, size_t n, int level)
{
  Status<size_t> s = NOT_FOUND;
  int found_level = level;
  while (s.state == NOT_FOUND && found_level < storage_hierarchy_size)
  {
    s = storage_hierarchical_matrix[matrix_index][found_level]->fread(
        fi, result, offset, size, n);
    if (s.state == NOT_FOUND)
      found_level += 1;
    else if (found_level == 0) {
      total_NLS_read += s.return_value;
    } else {
      total_PFS_read += s.return_value;
    }
  }
  if (s.state == NOT_FOUND)
  {
    std::cout << "File : " << fi->get_name()
              << " could not be found anywhere. Requested level: " +
                     std::to_string(level) + " max level permitted: " +
                     std::to_string(found_level - 1) +
                     ". Level 0 stream: " +
                     std::to_string((long) fi->get_file_stream(0)) +
                     ". Level 1 stream: " +
                     std::to_string((long) fi->get_file_stream(1)) +
                     ". Exiting...\n";
    exit(1);
  }

  if (found_level != level)
  {
    s.state = MISS;
    // f->get_info()->set_storage_level(found_level);

    debug_write("File : " + fi->get_name() +
                " cache miss. Target level: " + std::to_string(level) +
                " Actual level: " + std::to_string(found_level));
  }
  return s;
}

Status<ssize_t>
HierarchicalDataPlane::base_read_from_storage(FileInfo *fi, char *result,
                                              uint64_t offset, size_t n,
                                              int level, bool _64_option)
{
  Status<ssize_t> s = NOT_FOUND;
  int found_level = level;
  while (s.state == NOT_FOUND && found_level < storage_hierarchy_size)
  {
    s = storage_hierarchical_matrix[matrix_index][found_level]->read(
        fi, result, offset, n, _64_option);
    if (s.state == NOT_FOUND)
      found_level += 1;
  }
  if (s.state == NOT_FOUND)
  {
    std::cout << "File : " << fi->get_name()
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

  if (found_level != level)
  {
    s = MISS;
    // f->get_info()->set_storage_level(found_level);

    debug_write("File : " + fi->get_name() +
                " cache miss. Target level: " + std::to_string(level) +
                " Actual level: " + std::to_string(found_level));
  }
  return s;
}

void *HierarchicalDataPlane::mmap(void *addr, size_t length, int prot,
                                  int flags, int fd, off_t offset)
{
  auto *fi = metadata_container->get_metadata_from_fildes(fd);
  if (!fi)
  {
    {
      std::ostringstream address;
      address << addr;
      std::string addr_name = address.str();
      debug_write("Stray mmap(" + addr_name + ", " + std::to_string(length) +
                  ", " + std::to_string(prot) + ", " +
                  std::to_string(flags) + ", " + std::to_string(fd) + ", " +
                  std::to_string(offset) +
                  "). PID =  " + std::to_string(getpid()));
    }
    return get_fs_driver(storage_hierarchy_size - 1)
        ->passthrough_lib_mmap(addr, length, prot, flags, fd, offset);
  }
  {
    std::ostringstream address;
    address << addr;
    std::string addr_name = address.str();
    debug_write("mmap(" + addr_name + ", " + std::to_string(length) +
                ", ..., " + std::to_string(prot) + ", " +
                std::to_string(flags) + ", " + std::to_string(fd) + ", " +
                std::to_string(offset) + "). PID =  " + std::to_string(getpid()));
  }

  return mmap(addr, length, prot, flags, fi, offset);
}

void *HierarchicalDataPlane::mmap(void *addr, size_t length, int prot,
                                  int flags, FileInfo *fi, off_t offset)
{
  void *res;
  if (profiler)
  {
    TimeSubmission ts;
    ts.set_start();
    res = base_mmap(addr, length, prot, flags, fi, offset);
    ts.set_end();
    profiler->submit_client_read_time(ts);
    if (metadata_container->is_train_file(fi->get_name()))
    {
      check_epoch_finish(length);
    }
  }
  else
  {
    res = base_mmap(addr, length, prot, flags, fi, offset);
  }
  return res;
}

// MODULAR -> acho que faz cenas
void *HierarchicalDataPlane::base_mmap(void *addr, size_t length, int prot,
                                       int flags, FileInfo *fi, off_t offset)
{
  if (offset >= fi->_get_size())
  {

    debug_write("Tried to mmap from offset: " + std::to_string(offset) +
                " which goes beyond file size: " +
                std::to_string(fi->_get_size()) + " name: " + fi->get_name());
    // TODO careful with this return !!!!
    return (void *)-1;
  }

  // it's crucial that we always use this storage_level "snapshot" since it
  // can be changes in parallel
  int storage_level = fi->get_storage_level();
  size_t requested_size =
      length + offset > fi->_get_size() ? fi->_get_size() - offset : length;

  debug_write("client reading from level " + std::to_string(storage_level) +
              " file " + fi->get_name() +
              " with offset: " + std::to_string(offset) +
              " and size: " + std::to_string(requested_size));

  // Open check phase
  if (!transparent_api && fi->has_shareable_file_descriptors() &&
      is_file_system(storage_level))
  {
    check_open_phase(fi, storage_level);
  }
  Status<void *> read_status = nullptr;
  if (control_handler->uses_async_calls())
  {
    read_status =
        mmap_from_storage(addr, length, prot, flags, fi, offset, storage_level);
    // Started reading must be called after read so that the first read opens
    // de file if fs driver.
    if (read_status.state == SUCCESS)
    {
      // MODULAR: for HVAC, if it cannot be placed, then an eviction is made
      // to free space
      if (control_handler->check_placement_validity(
              dynamic_cast<PlacedFileInfo *>(fi)))
      {
        // Since mmap does not do any I/O so Monarch brings the entire sample
        auto *f = new File(fi, offset, 1);
        get_fs_driver(storage_level)->open_descriptor(fi, O_RDWR, false, false);
        control_handler->place(f);
      }
    }
  }
  else
  {
    // MODULAR: for HVAC, if it cannot be placed, then an eviction is made to
    // free space
    if (control_handler->check_placement_validity(
            dynamic_cast<PlacedFileInfo *>(fi)))
    {
      // Monarch brings the entire sample synchronously
      auto *f = new File(fi, offset, 1);
      control_handler->place(f);
      // update variable with new storage
      storage_level = fi->get_storage_level();
    }
    read_status =
        mmap_from_storage(addr, length, prot, flags, fi, offset, storage_level);
  }
  // TODO this mechanism needs to be added with prefetch + relaxed read
  // Close check phase. Transparent uses the close method for this.
  if (fi->has_shareable_file_descriptors() && !transparent_api &&
      is_file_system(storage_level))
  {
    check_close_phase(fi, requested_size, offset, storage_level);
  }
  return read_status.return_value;
}

Status<void *> HierarchicalDataPlane::mmap_from_storage(void *addr,
                                                        size_t length, int prot,
                                                        int flags, FileInfo *fi,
                                                        off_t offset,
                                                        int level)
{
  Status<void *> s = NOT_FOUND;
  if (profiler)
  {
    StatSubmission ss;
    ss.set_start();
    s = base_mmap_from_storage(addr, length, prot, flags, fi, offset, level);
    ss.set_end();
    ss.set_n_bytes(length);
    profiler->submit_storage_client_read(ss, level);
  }
  else
  {
    s = base_mmap_from_storage(addr, length, prot, flags, fi, offset, level);
  }
  return s;
}

Status<void *>
HierarchicalDataPlane::base_mmap_from_storage(void *addr, size_t length,
                                              int prot, int flags, FileInfo *fi,
                                              off_t offset, int level)
{
  Status<void *> s = NOT_FOUND;
  int found_level = level;
  while (s.state == NOT_FOUND && found_level < storage_hierarchy_size)
  {
    if (is_file_system(found_level))
    {
      s = get_fs_driver(found_level)
              ->passthrough_lib_mmap(addr, length, prot, flags,
                                     fi->get_file_descriptor(level), offset);
      if (s.return_value == MAP_FAILED)
      {
        s.state = NOT_FOUND;
        {
          debug_write(
              "MAP_FAILED. errno: " + std::string(std::strerror(errno)) +
              ". on file: " + fi->get_name() +
              " fd: " + std::to_string(fi->get_file_descriptor(level)));
        }
      }
    }
    else
    {
      // TODO dont know if this works
      char *ptr;
      get_driver(found_level)->read(fi, ptr, offset, length, false);
      s = {ptr};
    }
    if (s.state == NOT_FOUND)
      found_level += 1;
  }
  if (s.state == NOT_FOUND)
  {
    std::cout << "File : " << fi->get_name()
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

  if (found_level != level)
  {
    s = MISS;

    debug_write("Cache miss. Target level: " + std::to_string(level) +
                " Actual level: " + std::to_string(found_level));
  }
  return s;
}

Status<ssize_t> HierarchicalDataPlane::write(File *f, int level)
{
  Status<ssize_t> s = SUCCESS;
  if (profiler)
  {
    StatSubmission write_submission;
    write_submission.set_start();
    s = storage_hierarchical_matrix[matrix_index][level]->write(f);
    write_submission.set_end();
    write_submission.set_n_bytes(f->get_requested_size());
    profiler->submit_storage_write(write_submission, level);
  }
  else
  {
    s = storage_hierarchical_matrix[matrix_index][level]->write(f);
  }
  return s;
}

Status<ssize_t> HierarchicalDataPlane::remove(FileInfo *fi, int level)
{
  return storage_hierarchical_matrix[matrix_index][level]->remove(fi);
}

File *HierarchicalDataPlane::remove_for_copy(FileInfo *fi, int level)
{
  return storage_hierarchical_matrix[matrix_index][level]->remove_for_copy(fi);
}

int HierarchicalDataPlane::get_target_class_from_id(int id)
{
  return metadata_container->get_metadata(id)->get_target();
}

size_t HierarchicalDataPlane::get_file_size(const std::string &filename)
{
  return metadata_container->get_metadata(filename)->_get_size();
}

size_t HierarchicalDataPlane::get_file_size_from_id(int id)
{
  return metadata_container->get_metadata(id)->_get_size();
}

int HierarchicalDataPlane::get_target_class(const std::string &filename)
{
  return metadata_container->get_metadata(filename)->get_target();
}

void HierarchicalDataPlane::check_epoch_finish(size_t n)
{
  std::unique_lock<std::mutex> ul(epoch_change_mutex);
  epoch_size_signal += n;
  if (epoch_size_signal == metadata_container->get_train_full_size())
  {
    profiling_service->signal_finished_epoch();
    epoch_size_signal = 0;
  }
}

ctpl::thread_pool *HierarchicalDataPlane::t_pool(int storage_index)
{
  if (!shared_thread_pool)
    return storage_hierarchy_thread_pools[storage_index];
  return storage_hierarchy_thread_pools[0];
}

int HierarchicalDataPlane::get_storage_hierarchical_matrix_index(
    int rank_, int worker_id_)
{
  return worker_id_ + rank_ * num_workers;
}

// ignores worker_id for now
// TODO stability should be reached when all storage level are 99.99% full and
// not related to index. The if is kind of strange, but for now does no harm
int HierarchicalDataPlane::get_list_index(int rank_, int worker_id_,
                                          int local_index)
{
  if (local_index == metadata_container->get_file_count() - 1)
    reached_stability = true;
  return metadata_container->get_id(rank_, local_index);
}

bool HierarchicalDataPlane::is_file_system(int level)
{
  return storage_hierarchical_matrix[matrix_index][level]->file_system_type();
}

FileSystemDriver *HierarchicalDataPlane::get_fs_driver(int level)
{
  auto *driver = storage_hierarchical_matrix[matrix_index][level];
  if (driver->alloc_type())
  {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  }
  return (FileSystemDriver *)driver;
}

bool HierarchicalDataPlane::is_allocable(int rank_, int worker_id_, int level)
{
  int line = get_storage_hierarchical_matrix_index(rank_, worker_id_);
  return storage_hierarchical_matrix[line][level]->alloc_type();
}

bool HierarchicalDataPlane::is_allocable(int level)
{
  return storage_hierarchical_matrix[matrix_index][level]->alloc_type();
}

bool HierarchicalDataPlane::is_blocking(int level)
{
  auto *driver = storage_hierarchical_matrix[matrix_index][level];
  if (driver->alloc_type())
  {
    return ((AllocableDataStorageDriver *)driver)->blocking_type();
  }
  return false;
}

bool HierarchicalDataPlane::is_eventual(int level)
{
  auto *driver = storage_hierarchical_matrix[matrix_index][level];
  if (driver->alloc_type())
  {
    return ((AllocableDataStorageDriver *)driver)->eventual_type();
  }
  return false;
}

AllocableDataStorageDriver *
HierarchicalDataPlane::get_alloc_driver(int rank_, int worker_id_, int level)
{
  int line = get_storage_hierarchical_matrix_index(rank_, worker_id_);
  return (AllocableDataStorageDriver *)storage_hierarchical_matrix[line][level];
}

AllocableDataStorageDriver *HierarchicalDataPlane::get_alloc_driver(int level)
{
  return (AllocableDataStorageDriver *)
      storage_hierarchical_matrix[matrix_index][level];
}

BlockingAllocableDataStorageDriver *
HierarchicalDataPlane::get_blocking_alloc_driver(int level)
{
  return (BlockingAllocableDataStorageDriver *)
      storage_hierarchical_matrix[matrix_index][level];
}

DataStorageDriver *HierarchicalDataPlane::get_driver(int rank_, int worker_id_,
                                                     int level)
{
  int line = get_storage_hierarchical_matrix_index(rank_, worker_id_);
  return storage_hierarchical_matrix[line][level];
}

DataStorageDriver *HierarchicalDataPlane::get_driver(int level)
{
  return storage_hierarchical_matrix[matrix_index][level];
}

// TODO does not count level 0 if it's in-memory type with prefetch
int HierarchicalDataPlane::free_level(int rank_, int worker_id_, FileInfo *fi,
                                      int offset)
{
  for (int i = offset; i < storage_hierarchy_size - 1; i++)
    if (is_allocable(rank_, worker_id_, i))
    {
      auto *driver = get_alloc_driver(rank_, worker_id_, i);
      if ((type != "prefetch_enabled" || !driver->in_memory_type()) &&
          !driver->becomesFull(fi))
        return i;
    }
  return -1;
}

// TODO more generic
int HierarchicalDataPlane::alloc_free_level(FileInfo *fi, int offset)
{
  for (int i = offset; i < storage_hierarchy_size - 1; i++)
  {
    if (get_alloc_driver(i)->conditional_allocate_storage(fi).state !=
        STORAGE_FULL)
    {
      return i;
    }
  }
  return -1;
}

int HierarchicalDataPlane::free_level(FileInfo *fi, int offset)
{
  for (int i = offset; i < storage_hierarchy_size - 1; i++)
  {
    if (!get_alloc_driver(i)->becomesFull(fi))
    {
      return i;
    }
  }
  return -1;
}

EventualAllocableDataStorageDriver *
HierarchicalDataPlane::get_eventual_alloc_driver(int level)
{
  return (EventualAllocableDataStorageDriver *)
      storage_hierarchical_matrix[matrix_index][level];
}

int HierarchicalDataPlane::eventual_free_level(FileInfo *fi, int offset)
{
  for (int i = offset; i < storage_hierarchy_size - 1; i++)
  {
    if (!get_eventual_alloc_driver(i)->eventual_becomesFull(fi))
    {
      return i;
    }
  }
  return -1;
}

bool HierarchicalDataPlane::enforce_rate_limit()
{
  if (rate_limiter != nullptr)
    return rate_limiter->rate_limit();
  return false;
}

void HierarchicalDataPlane::enforce_rate_brake(int new_brake_id)
{
  std::cout << "Method not available" << std::endl;
  exit(1);
}

void HierarchicalDataPlane::enforce_rate_continuation(
    int new_brake_release_id)
{
  std::cout << "Method not available" << std::endl;
  exit(1);
}

void HierarchicalDataPlane::apply_job_termination()
{
  if (rate_limiter != nullptr)
    rate_limiter->apply_job_termination();
}

void HierarchicalDataPlane::apply_job_start()
{
  if (rate_limiter != nullptr)
    rate_limiter->apply_job_start();
}

void HierarchicalDataPlane::await_termination()
{
  if (rate_limiter != nullptr)
    rate_limiter->await_termination();
}

void HierarchicalDataPlane::set_total_jobs(int iter_size)
{
  if (rate_limiter != nullptr)
    rate_limiter->set_total_jobs(iter_size);
}

void HierarchicalDataPlane::init(bool transparent_api_)
{
  transparent_api = transparent_api_;
  worker_id = 0;
  rank = 0;
  instance_id = 0;
  matrix_index = 0;
  {
    debug_write("Init called by PID: " + std::to_string(getpid()));
  }
  if (transparent_api)
  {
    for (int i = 0; i < storage_hierarchy_size; i++)
    {
      if (is_file_system(i))
      {
        get_fs_driver(i)->enable_transparent_api();
      }
    }
  }
  else
  {
    std::cout << "init function" << std::endl;
    metadata_init();
    // TODO: metadata is only initiated in here, but I try to pass its address
    // when creating the class to distribution_policy
  }
}

void HierarchicalDataPlane::metadata_init()
{
  std::cout << self_ip << ": Metadata container initializing!" << std::endl;
  metadata_container->init();
  std::cout << self_ip << ": Metadata container initialized!" << std::endl;
  distribution_policy->set_metadata_container(metadata_container);
  if (USE_MERCURY)
  {
    messaging = MercuryMessaging::Get_Instance(self_ip, workers_ip, distribution_policy, debug_logger);
  }
  else
  {
    messaging = new TcpMessaging(self_ip, workers_ip, debug_logger);
  }
  std::cout << "num of workers: " << workers_ip.size() << std::endl;
  auto updater =
      std::thread(&Messaging::updater, messaging, distribution_policy);

  updater.detach();
  auto exchanger = std::thread(&Messaging::exchanger, messaging, workers_ip,
                               self_ip, distribution_policy);
  exchanger.detach();

  auto byte_timeout_log = std::thread(&HierarchicalDataPlane::byte_timeout_log, this);
  byte_timeout_log.detach();

  debug_write("Metadata container initialized!");

  if (world_size > 1 || num_workers > 1)
  {
    metadata_container->make_partition(rank, world_size, worker_id,
                                       num_workers);

    debug_write("Metadatada container has partitioned file count set to: " +
                std::to_string(metadata_container->get_file_count()));

    for (int w = 0; w < num_workers; w++)
    {
      for (int r = 0; r < world_size; r++)
      {
        for (int i = 0; i < storage_hierarchy_size - 1; i++)
        {
          if (is_allocable(r, w, i))
          {
            auto *driver = get_alloc_driver(r, w, i);
            size_t total_size = driver->get_max_storage_size();
            size_t new_size =
                std::floor(total_size / (num_workers * world_size));
            driver->resize(new_size);
          }
        }
      }
    }

    debug_write("Allocable drivers max_storage_size have been resized "
                "according to the given partition");
  }

  if (instance_id == 0)
  {
    auto dirs = metadata_container->get_dirs_for_environment();
    // ignore source level
    for (int i = 0; i < storage_hierarchy_size - 1; i++)
    {
      (storage_hierarchical_matrix[matrix_index][i])
          ->create_environment(dirs, true);
    }
    (storage_hierarchical_matrix[matrix_index][storage_hierarchy_size - 1])
        ->create_environment(dirs, false);

    debug_write("Instance 0 created storage environment");
  }

  control_handler->prepare_environment();

  // TODO take this out of here. logic in the wrong place
  if (storage_hierarchy_size > 1)
  {
    if (control_handler->get_placement_policy() == PUSH_DOWN)
    {
      size_t full_capacity = 0;
      for (int i = 0; i < storage_hierarchy_size - 1; i++)
      {
        if (is_allocable(i))
        {
          full_capacity += get_alloc_driver(i)->get_max_storage_size();
        }
      }
      becomes_full = metadata_container->get_full_size() > full_capacity;
    }
    else
    {
      becomes_full = metadata_container->get_full_size() >
                     get_alloc_driver(0)->get_max_storage_size();
    }
    std::string b_f = becomes_full ? "true" : "false";

    debug_write("First storage level becomes full: " + b_f);
  }

  is_training = true;
}

void HierarchicalDataPlane::start()
{
  if (rank == -1)
  {
    debug_write("Adjusting rank...");
    rank = 0;
  }

  if (worker_id == -1)
  {
    debug_write("Adjusting worker_id");
    worker_id = 0;
  }

  if (profiling_service)
  {
    profiling_service->start();
  }

  /* TODO
  synchronization_thread_pool->push([this](int id){start_sync_loop(0);});
   */
}

// TODO use decent method -> print to file in home_dir
std::vector<std::string> HierarchicalDataPlane::configs()
{
  std::vector<std::string> res;
  res.push_back("- HierarchicalModule\n");
  res.push_back("\t- hierarchy " + std::to_string(storage_hierarchy_size) +
                "\n");
  res.push_back(
      "\t\thierarchy_size: " + std::to_string(storage_hierarchy_size) + "\n");
  std::string b = shared_thread_pool ? "true" : "false";
  res.push_back("\t\tshared_pool: " + b + "\n");
  res.push_back(
      "\t\ttotal_used_threads: " + std::to_string(total_used_threads) + "\n");

  for (int i = 0; i < storage_hierarchy_size; i++)
  {
    res.push_back("\t\t- storage_driver_" + std::to_string(i) + ":\n");
    if (!shared_thread_pool)
    {
      res.push_back("\t\t\tthread_pool_size: " +
                    std::to_string(storage_hierarchy_thread_pools[i]->size()) +
                    "\n");
    }

    auto *driver = storage_hierarchical_matrix[matrix_index][i];
    for (const auto &str : driver->configs())
      res.push_back("\t\t\t" + str);
  }

  return res;
}

void HierarchicalDataPlane::print()
{
  if (instance_id == 0)
    for (const auto &str : configs())
      std::cout << str;
}

int HierarchicalDataPlane::get_file_count()
{
  return metadata_container->get_file_count();
}

void HierarchicalDataPlane::make_blocking_drivers()
{
  for (int i = 0; i < storage_hierarchy_size - 1; i++)
  {
    if (is_allocable(i))
    {
      std::cerr << "[BlockingAllocableDataStorageDriver] Lucena: I have no idea how this works and I'm not implementing it rn" << std::endl;
      exit(1);
      /*storage_hierarchical_matrix[matrix_index][i] =
          new BlockingAllocableDataStorageDriver(get_alloc_driver(i));*/
    }
  }
}

void HierarchicalDataPlane::make_eventual_drivers()
{
  for (int i = 0; i < storage_hierarchy_size - 1; i++)
  {
    if (is_allocable(i))
    {
      std::cerr << "[EventualAllocableDataStorageDriver] Lucena: I have no idea how this works and I'm not implementing it rn" << std::endl;
      exit(1);
      /*storage_hierarchical_matrix[matrix_index][i] =
          new EventualAllocableDataStorageDriver(get_alloc_driver(i));*/
    }
  }
}

void HierarchicalDataPlane::debug_write(const std::string &msg)
{
  debug_logger->_write("[HierarchicalDataPlane] " + msg);
}

void HierarchicalDataPlane::set_distributed_params(int rank_, int worker_id_)
{
  HierarchicalDataPlane::rank = rank_;
  HierarchicalDataPlane::worker_id = worker_id_;
  HierarchicalDataPlane::matrix_index =
      get_storage_hierarchical_matrix_index(rank, worker_id);
}

void HierarchicalDataPlane::start_sync_loop(int offset)
{
  if (world_size == 1 && num_workers == 1)
    return;
  while (placed_samples !=
         metadata_container->get_iter_size())
  { // TODO: HVAC must do this
    // all the time, and
    // not only whilst the placed samples are
    // different from metadata_container?
    sleep(storage_sync_timeout);
    synchronize_storages(offset);
  }
}

// TODO doesn't support in-memory type due to eviction policy
// Its thread since the housekeeper does not interact with the neighbours
// storages
void HierarchicalDataPlane::synchronize_storages(int offset)
{
  // if (!reached_stability || !distribution_policy->receives_updates()) {
  if (!reached_stability)
  {
    for (int i = 0; i < placed_samples; i++)
    {
      for (int r = 0; r < world_size; r++)
      {
        for (int w = 0; w < num_workers; w++)
        {
          // dont update your own storage
          if (get_storage_hierarchical_matrix_index(r, w) != matrix_index)
          {
            int index = get_list_index(r, w, neighbours_index);
            auto *fi =
                metadata_container->get_metadata_from_ordered_id(r, index);
            if (fi->get_storage_level() == storage_hierarchy_size - 1)
            {
              int level = free_level(r, w, fi, offset);
              if (level > 0)
              {
                get_alloc_driver(r, w, level)->allocate_storage(fi);
                fi->loaded_to(level);
              }
            }
          }
        }
      }
      neighbours_index++;
    }
    debug_write("During synchronization neighbours_index was updated to:" +
                std::to_string(neighbours_index));
  }
}

Messaging *HierarchicalDataPlane::get_messaging() { return messaging; }

void HierarchicalDataPlane::set_policy(std::string policy)
{
  std::string debug_message = "[HierarchicalDataPlane, " + self_ip + "] Policy: " + policy;
  std::cout << debug_message << std::endl;
  /*if (policy == "DistMonarch")
  {
    distribution_policy = new DistMonarchPolicy(
        self_ip, workers_ip, &erase_mutex, &files_caching, debug_logger,
        &storage_hierarchical_matrix, &matrix_index, USE_MERCURY);
  }
  else if (policy == "HVAC")
  {
    distribution_policy = new HVACPolicy(
        self_ip, workers_ip, &erase_mutex, &files_caching, debug_logger,
        &storage_hierarchical_matrix, &matrix_index, storage_hierarchy_size,
        control_handler, USE_MERCURY);
  } else*/ if (policy == "naive_rep") {
    debug_write("Naive Replication started");
    distribution_policy = new NaiveReplication(
      self_ip, workers_ip, &erase_mutex, &files_caching, debug_logger, this,
      &storage_hierarchical_matrix, &matrix_index, USE_MERCURY);
  }

  char *prefetch_env = std::getenv("PREFETCH");
  if (prefetch_env != nullptr) {
    distribution_policy->does_prefetch = strncmp(prefetch_env, "true", 4) == 0;
  }
}
