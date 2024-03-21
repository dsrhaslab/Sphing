#ifndef THESIS_METADATA_FILE_INFO_H
#define THESIS_METADATA_FILE_INFO_H

#include <string>

class MetadataFileInfo {
private:
  int32_t id;
  std::string name;
  int64_t size;
  int32_t target;

public:
  MetadataFileInfo(int32_t id, std::string name, int64_t size, int32_t target)
      : id(id), name(name), size(size), target(target){};
  int32_t id() { return id; };
  std::string name() { return name; };
  int64_t size() { return size; };
  int32_t target() { return target; }
  void set_id(int32_t id) { this->id = id; };
  void set_name(std::string name) { this->name = name; };
  void set_size(int64_t size) { this->size = size; };
  void set_target(int32_t target) { this->target = target; };
};

#endif // THESIS_FILE_INFO_H
