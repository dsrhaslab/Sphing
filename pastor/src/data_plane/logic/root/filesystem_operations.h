/*#ifndef FILESYSTEM_OPERATIONS_H
#define FILESYSTEM_OPERATIONS_H

#include "storage_drivers/data_storage_driver.h"
#include "storage_drivers/file_system_driver.h"
#include <vector>

class FileSystemOperations {
private:
  std::vector<std::vector<DataStorageDriver *>> storage_hierarchical_matrix;
  int matrix_index;
  int storage_hierarchy_size;

public:
  FileSystemDriver *get_fs_driver(int level);
  DataStorageDriver *get_driver(int level);
};

#endif // FILESYSTEM_OPERATIONS_H
*/