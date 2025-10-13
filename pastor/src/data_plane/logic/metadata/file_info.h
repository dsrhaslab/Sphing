//
// Created by dantas on 19/10/20.
//

#ifndef THESIS_FILE_INFO_H
#define THESIS_FILE_INFO_H

#include <string>
#include <atomic>
#include <mutex>
#include <tuple>
#include <vector>
#include <memory>

/*
 * File id might change during epochs, but that behavior it's not harmful.
 */

class FileInfo {
private:
    size_t size;

protected:
    int target;
    std::string filename;
    int storage_level;

    uint64_t _offset = 0;

    //TODO this should be in another class
    bool shareable_file_descriptors;
    int last_storage_level_read;
    //tuple = [(fd, n_reading, client_is_reading)]
    //std::vector<std::tuple<int, int, bool>> descriptors;
    //tuple = [(fd, n_client_reading, n_background_reading)]
    std::vector<std::tuple<FILE*, int, int>> streams;
    std::vector<std::tuple<int, int, int>> descriptors;
    std::unique_ptr<std::mutex> mutex;
public:
    FileInfo(std::string f, size_t size, int origin_level, bool has_shareable_file_descriptors);
    FileInfo(std::string f, size_t size, int origin_level, bool has_shareable_file_descriptors, int t);
    virtual ~FileInfo()= default;

    const std::string &get_name() const;
    size_t _get_size() const;
    int get_storage_level();
    virtual void loaded_to(int level);
    int get_target();
    void set_target(int t);
    bool has_shareable_file_descriptors();
    std::unique_ptr<std::mutex>& get_mutex();
    bool storage_changed();
    int get_last_storage_read() const;
    FILE *get_file_stream(int level);
    int get_file_descriptor(int level);
    int update_last_storage_read();
    uint64_t get_offset();
    void set_offset(uint64_t offset);
    void add_offset(uint64_t offset);
    std::tuple<FILE*, int, int>& get_stream_info(int level);
    std::tuple<int, int, int>& get_descriptor_info(int level);
    std::tuple<int, int, int>& get_descriptor_info_lsr();
};

#endif //THESIS_FILE_INFO_H
