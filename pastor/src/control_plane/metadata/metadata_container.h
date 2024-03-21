//
// Created by dantas on 14/02/21.
//

#ifndef THESIS_METADATA_CONTAINER_H
#define THESIS_METADATA_CONTAINER_H

#include "file_info.h"
#include "metadata_file_info.h"
#include <map>
#include <memory>
#include <tuple>
#include <unordered_map>
#include <vector>

class MetadataContainer {
  std::string regex;
  int target_count;
  bool has_subdirs;
  std::vector<std::tuple<std::string, long>> dirs_file_count;

  int create_target_entry(const std::string &target_dir);
  MetadataFileInfo *parse_file(const std::string &path,
                               const std::string &filename);

public:
  std::string data_dir;
  std::unordered_map<std::string, int> target_class_to_id;
  std::vector<MetadataFileInfo *> infos;
  int file_count;
  size_t full_size;
  int epochs;
  int storage_source_level;
  bool shuffling_enabled;
  std::vector<int> shuffling_seeds;

  MetadataContainer(const std::string &data_dir, const std::string &regex,
                    int hierarchy_size, int epochs);
  void parse();
  std::vector<std::tuple<std::string, long>> get_data_source_infos();
  std::vector<std::string> configs();
};

#endif // THESIS_METADATA_CONTAINER_H
