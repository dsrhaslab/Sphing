#ifndef THESIS_US_SERVER_GRPC_H
#define THESIS_US_SERVER_GRPC_H

#include "us_client_grpc.h"
#include "us_server_grpc.h"
#include <iostream>
#include <netinet/in.h>
#include <unistd.h>

#include "../../../../../data_plane/interfaces/intrusive/imonarch.h"

void handle_remote_request(IMonarch *data_plane, int *res, int *return_value_t,
                           int sock);

#endif // THESIS_US_SERVER_H
