#ifndef NAIVE_REPLICATION_H
#define NAIVE_REPLICATION_H

#include "replication.h"

class NaiveReplication : public Replication {
public:
    Logger *debug_logger;
    virtual bool should_store_file(std::string self_ip, FileInfo *fi) = 0;
protected:
private:
};

#endif // NAIVE_REPLICATION_H