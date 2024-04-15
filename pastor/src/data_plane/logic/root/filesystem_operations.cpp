/*#include "filesystem_operations.h"
#include "../handlers/control_handler.h"
#include "../metadata/file_info.h"
#include "hierarchical_data_plane.h"

// TODO: check if storage_hierarchical_matrix and matrix_index are relevant
// fields to HierarchicalDataPlane -> na verdade ver direito se não é melhor
// enviar os campos isolados por argumento, nem que seja só os endereços

void debug_write(const std::string &msg, Logger *hdp_logger) {
  if (hdp_logger->is_activated()) {
    hdp_logger->_write(msg);
  }
}

FileSystemDriver *FileSystemOperations::get_fs_driver(int level) {
  auto *driver = storage_hierarchical_matrix[matrix_index][level];
  if (driver->alloc_type()) {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  } else {
    return (FileSystemDriver *)driver;
  }
}

DataStorageDriver *FileSystemOperations::get_driver(int level) {
  return storage_hierarchical_matrix[matrix_index][level];
}

int open(const char *pathname, int flags, mode_t mode, bool _64_option,
         absl::string_view decoded_filename) {

  std::string s_pathname(pathname);

  if (decoded_filename.length() == s_pathname.length()) {
    int fd = get_fs_driver() return open(pathname, flags, _64_option);
  }
}

ssize_t FileSystemOperations::read(FileInfo *fi, char *result, uint64_t offset,
                                   size_t n, bool _64_option,
                                   ProfilerProxy *profiler) {
  ssize_t bytes_size = 0;
  if (profiler) {
    TimeSubmission ts;
    ts.set_start();
    bytes_size = base_read(fi, result, offset, n, _64_option);
    ts.set_end();
    profiler->submit_client_read_time(ts);
    if (hdp->metadata_container->is_train_file(fi->get_name())) {
      hdp->check_epoch_finish(bytes_size);
    }
  } else {
    bytes_size = base_read(fi, result, offset, n, _64_option);
  }
  return bytes_size;
}

void FileSystemOperations::check_open_phase(FileInfo *fi, int storage_level,
                                            bool uses_large_seq_reads,
                                            ProfilerProxy *profiler) {
  bool has_opened;
  if (uses_large_seq_reads && fi->get_file_descriptor(storage_level) != -1) {
    has_opened = get_fs_driver(storage_level)
                     ->open_descriptor(fi, O_RDONLY, false, true) == 1;
    if (profiler && has_opened) {
      profiler->submit_client_metadata_request("open", storage_level);
    }
  } else if (!uses_large_seq_reads) {
    has_opened = get_fs_driver(storage_level, &hdp->storage_hierarchical_matrix,
                               hdp->matrix_index)
                     ->open_descriptor(fi, O_RDONLY, false, true) == 1;
    if (profiler && has_opened) {
      profiler->submit_client_metadata_request("open", storage_level);
    }
  }
}

void FileSystemOperations::check_close_phase(FileInfo *fi,
                                             size_t requested_size,
                                             uint64_t offset, int storage_level,
                                             ProfilerProxy *profiler) {
  bool has_closed = true;
  if (offset + requested_size >= fi->_get_size() &&
      is_file_system(storage_level)) {
    has_closed = get_fs_driver(storage_level)->close_descriptor(fi, true) == 1;

    if (profiler && has_closed) {
      profiler->submit_client_metadata_request("close", storage_level);
    }
  }
  if (fi->storage_changed() &&
      fi->get_file_descriptor(fi->get_last_storage_read()) != -1) {
    has_closed = get_fs_driver(fi->get_last_storage_read())
                     ->close_descriptor(fi, true) == 1;

    if (profiler && has_closed) {
      profiler->submit_client_metadata_request("close",
                                               fi->get_last_storage_read());
    }
  }

  fi->update_last_storage_read();
}

Status<ssize_t>
FileSystemOperations::base_read_from_storage(FileInfo *fi, char *result,
                                             uint64_t offset, size_t n_bytes,
                                             int level, bool _64_option) {

  Status<ssize_t> s = NOT_FOUND;
  int found_level = level;
  while (s.state == NOT_FOUND && found_level < storage_hierarchy_size) {
    s = storage_hierarchical_matrix[matrix_index][found_level]->read(
        fi, result, offset, n_bytes, _64_option);
    if (s.state == NOT_FOUND)
      found_level++;
  }
  if (s.state == NOT_FOUND) {
    std::cerr << "File: " << fi->get_name()
              << " could not be found anywhere. Requested level: "
              << std::to_string(level) + " max level permitted: " +
                     std::to_string(found_level - 1) +
                     ". Level 0 descriptor: " +
                     std::to_string(fi->get_file_descriptor(0)) +
                     ". Level 1 descriptor: " +
                     std::to_string(fi->get_file_descriptor(1)) +
                     ". Exitting..."
              << std::endl;
    exit(1);
  }

  if (found_level != level) {
    debug_write("File: " + fi->get_name() +
                    " cache miss. Target level: " + std::to_string(level) +
                    ". Actual level: " + std::to_string(found_level) + ".",
                hdp->debug_logger);
  }
}

Status<ssize_t> read_from_storage(bool client_requ, File *f, int level,
                                  HierarchicalDataPlane *hdp) {
  return read_from_storage(client_requ, f->get_info(), f->get_content(),
                           f->get_offset(), f->get_requested_size(), level,
                           false, hdp);
}

Status<ssize_t> read_from_storage(bool client_req, FileInfo *fi, char *result,
                                  uint64_t offset, size_t n_bytes, int level,
                                  bool _64_option, HierarchicalDataPlane *hdp) {
  Status<ssize_t> s = NOT_FOUND;
  if (hdp->profiler) {
    StatSubmission ss;
    ss.set_start();
    s = base_read_from_storage(fi, result, offset, n_bytes, level, _64_option,
                               hdp);
    ss.set_end();
    ss.set_n_bytes(n_bytes);
    if (client_req) {
      hdp->profiler->submit_storage_client_read(ss, level);
    } else {
      hdp->profiler->submit_storage_background_read(ss, level);
    }
  } else {
    s = base_read_from_storage(fi, result, offset, n_bytes, level, _64_option,
                               hdp);
  }
  return s;
}

void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset,
           HierarchicalDataPlane *hdp) {
  auto *fi = hdp->metadata_container->get_metadata_from_fildes(fd);
  std::ostringstream address;
  address << addr;
  std::string addr_name = address.str();
  if (!fi) {
    debug_write("Stay mmap(" + addr_name + ", " + std::to_string(length) +
                    ", ...," + std::to_string(prot) + ", " +
                    std::to_string(flags) + ", " + std::to_string(fd) + ", " +
                    std::to_string(offset) +
                    "). PID = " + std::to_string(getpid()),
                hdp->debug_logger);
    return get_fs_driver(0, &hdp->storage_hierarchical_matrix,
                         hdp->matrix_index)
        ->passthrough_lib_mmap(addr, length, prot, flags, fd, offset);
  }

  debug_write("mmap(" + addr_name + ", " + std::to_string(length) + ", ...," +
                  std::to_string(prot) + ", " + std::to_string(flags) + ", " +
                  std::to_string(fd) + ", " + std::to_string(offset) +
                  "). PID = " + std::to_string(getpid()),
              hdp->debug_logger);

  return mmap(addr, length, prot, flags, fi, offset, hdp);
}

void *mmap(void *addr, size_t length, int prot, int flags, FileInfo *fi,
           off_t offset, HierarchicalDataPlane *hdp) {
  void *res;
  if (hdp->profiler) {
    TimeSubmission ts;
    ts.set_start();
    res = base_mmap(addr, length, prot, flags, fi, offset, hdp);
    ts.set_end();
    hdp->profiler->submit_client_read_time(ts);
    if (hdp->metadata_container->is_train_file(fi->get_name())) {
      hdp->check_epoch_finish(length);
    }
  } else {
    res = base_mmap(addr, length, prot, flags, fi, offset, hdp);
  }

  return res;
}

void *base_mmap(void *addr, size_t length, int prot, int flags, FileInfo *fi,
                off_t offset, HierarchicalDataPlane *hdp) {
  if (offset >= fi->_get_size()) {
    debug_write("Tried to mmap from offset: " + std::to_string(offset) +
                    " but file " + fi->get_name() +
                    " has size: " + std::to_string(fi->_get_size()),
                hdp->debug_logger);
    // sus
    return (void *)-1;
  }

  // imporatante usar sempre a snapshot deste nível de storage, visto que pode
  // sofrer mudanças em paralelo.
  int storage_level = fi->get_storage_level();
  size_t requested_size =
      length + offset > fi->_get_size() ? fi->_get_size() - offset : length;

  debug_write("client reading from level " + std::to_string(storage_level) +
                  " file " + fi->get_name() +
                  " with offset: " + std::to_string(offset) +
                  " and size: " + std::to_string(requested_size),
              hdp->debug_logger);

  if (!hdp->get_transparent_api() && fi->has_shareable_file_descriptors() &&
      hdp->is_file_system(storage_level)) {
    check_open_phase(fi, storage_level, hdp);
  }
  Status<void *> read_status = nullptr;
  if (hdp->get_control_handler()->uses_async_calls()) {
    read_status = mmap_from_storage(addr, length, prot, flags, fi, offset,
                                    storage_level, hdp);
    if (read_status.state == SUCCESS &&
        hdp->get_control_handler()->check_placement_validity(
            dynamic_cast<PlacedFileInfo *>(fi))) {
      auto *f = new File(fi, offset, 1);
      get_fs_driver(storage_level, &hdp->storage_hierarchical_matrix,
                    hdp->matrix_index)
          ->open_descriptor(fi, O_RDWR, false, false);
      hdp->get_control_handler()->place(f);
      storage_level = fi->get_storage_level();
    }
    read_status = mmap_from_storage(addr, length, prot, flags, fi, offset,
                                    storage_level, hdp);
  }

  // tem TODO: this mechanism needs to be added with prefetch + relaxed read
  // Close check phase. Transparent uses the close method for this.
  if (fi->has_shareable_file_descriptors() && !hdp->get_transparent_api() &&
      hdp->is_file_system(storage_level)) {
    check_close_phase(fi, requested_size, offset, storage_level, hdp->profiler,
                      hdp);
    return read_status.return_value;
  }
}

Status<void *> mmap_from_storage(void *addr, size_t length, int prot, int flags,
                                 FileInfo *fi, off_t offset, int level,
                                 HierarchicalDataPlane *hdp) {
  Status<void *> s = NOT_FOUND;
  if (hdp->profiler) {
    StatSubmission ss;
    ss.set_start();
    s = base_mmap_from_storage(addr, length, prot, flags, fi, offset, level,
                               hdp);
    ss.set_end();
    ss.set_n_bytes(length);
    hdp->profiler->submit_storage_client_read(ss, level);
  } else {
    s = base_mmap_from_storage(addr, length, prot, flags, fi, offset, level,
                               hdp);
  }
  return s;
}

Status<void *> base_mmap_from_storage(void *addr, size_t length, int prot,
                                      int flags, FileInfo *fi, off_t offset,
                                      int level, HierarchicalDataPlane *hdp) {
  Status<void *> s = NOT_FOUND;
  int found_level = level;

  for (; s.state == NOT_FOUND && found_level < hdp->storage_hierarchy_size;
       ++found_level) {
    if (hdp->is_file_system(found_level)) {
      s = get_fs_driver(found_level, &hdp->storage_hierarchical_matrix,
                        hdp->matrix_index)
              ->passthrough_lib_mmap(addr, length, prot, flags,
                                     fi->get_file_descriptor(found_level),
                                     offset);
      if (s.return_value == MAP_FAILED) {
        s.state = NOT_FOUND;
        debug_write("MAP_FAILED. errno: " + std::string(std::strerror(errno)) +
                        ". On file: " + fi->get_name() + " fd: " +
                        std::to_string(fi->get_file_descriptor(level)),
                    hdp->debug_logger);
      }
    } else {
      // tem todo que não sabe se isto funciona...
      char *ptr;
      get_driver(found_level, &hdp->storage_hierarchical_matrix,
                 hdp->matrix_index)
          ->read(fi, ptr, offset, length, false);
      s = {ptr};
    }
  }

  if (s.state == NOT_FOUND) {
    std::cerr << "File: " << fi->get_name()
              << " could not be found anywhere. Requested level: " +
                     std::to_string(level) + " max level permitted: " +
                     std::to_string(found_level - 1) +
                     ". Level 0 descriptor: " +
                     std::to_string(fi->get_file_descriptor(0)) +
                     ". Level 1 descriptor: " +
                     std::to_string(fi->get_file_descriptor(1)) +
                     ". Exitting..."
              << std::endl;
    exit(1);
  }

  if (found_level != level) {
    s = MISS;
    debug_write("Cache miss. Target level: " + std::to_string(level) +
                    " Actual level: " + std::to_string(found_level),
                hdp->debug_logger);
  }

  return s;
}

Status<ssize_t> write(File *f, int level, HierarchicalDataPlane *hdp) {
  Status<ssize_t> s = SUCCESS;
  if (hdp->profiler) {
    StatSubmission write_submission;
    write_submission.set_start();
    s = hdp->storage_hierarchical_matrix[hdp->matrix_index][level]->write(f);
    write_submission.set_end();
    write_submission.set_n_bytes(f->get_requested_size());
    hdp->profiler->submit_storage_write(write_submission, level);
  } else {
    s = hdp->storage_hierarchical_matrix[hdp->matrix_index][level]->write(f);
  }
  return s;
}
*/