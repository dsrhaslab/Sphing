#ifndef THESIS_METADATA_FILE_INFO_H
#define THESIS_METADATA_FILE_INFO_H

#include <string>

class MetadataFileInfo {
private:
  int32_t _id;
  std::string _name;
  int64_t _size;
  int32_t _target;

public:
  MetadataFileInfo(int32_t id, std::string name, int64_t size, int32_t target)
      : _id(id), _name(name), _size(size), _target(target){};
  int32_t id() { return _id; };
  std::string name() { return _name; };
  int64_t size() { return _size; };
  int32_t target() { return _target; }
  void set_id(int32_t id) { _id = id; };
  void set_name(std::string name) { _name = name; };
  void set_size(int64_t size) { _size = size; };
  void set_target(int32_t target) { _target = target; };
};

#endif // THESIS_FILE_INFO_H
