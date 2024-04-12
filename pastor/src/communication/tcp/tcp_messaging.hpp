#ifndef TCP_MESSAGING_H
#define TCP_MESSAGING_H

#include "../../data_plane/logic/root/hierarchical_data_plane.h"
#include <arpa/inet.h>
#include <iostream>
#include <mutex>
#include <string.h>
#include <sys/socket.h>
#include <vector>

#define UPDATER_PORT 50051
#define EXCHANGER_PORT 50052

class TcpMessaging {
public:
  void updater(HierarchicalDataPlane *hdp);
  void exchanger(HierarchicalDataPlane *hdp);
  void sender(int client, std::string file, int offset, int size,
              HierarchicalDataPlane *hdp);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                HierarchicalDataPlane *hdp);
};

#endif // TCP_MESSAGING_H