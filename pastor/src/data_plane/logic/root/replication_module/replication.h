#ifndef REPLICATION_MODULE_H
#define REPLICATION_MODULE_H

#include "src/helpers/logger.h"
#include "src/data_plane/logic/metadata/file_info.h"

class Replication {
public:
    Logger *debug_logger;
    virtual bool should_store_file(std::string self_ip, FileInfo *fi) = 0;
protected:
private:
};

#endif // REPLICATION_MODULE_H