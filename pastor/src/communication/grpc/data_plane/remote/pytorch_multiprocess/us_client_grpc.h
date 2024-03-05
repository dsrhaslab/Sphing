//
// Created by dantas on 13/05/21.
//

#ifndef THESIS_US_CLIENT_GRPC_H
#define THESIS_US_CLIENT_GRPC_H

#include "../../../../data_plane/logic/remote/pytorch_multiprocess/us_server.h"
#include <iostream>
#include <netinet/in.h>
#include <string>
#include <sys/un.h>
#include <unistd.h>

#define MAX_GENERAL_STRING_SIZE 100

class USClient_gRPC {
public:
  struct bind_info {
    int rank;
    char group[MAX_GENERAL_STRING_SIZE];
    char c_server_addr[MAX_GENERAL_STRING_SIZE];
    char dp_server_addr[MAX_GENERAL_STRING_SIZE];
  };

  void bind(int rank, const std::string &group,
            const std::string &c_server_addr, const std::string &dp_server_addr,
            int sock);
  USClient_gRPC();
  ~USClient_gRPC() {}
};

#endif // THESIS_US_CLIENT_H
