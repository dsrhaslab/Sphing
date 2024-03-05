#ifndef THESIS_US_SERVER_GRPC_H
#define THESIS_US_SERVER_GRPC_H

#include "../../../../data_plane/logic/remote/pytorch_multiprocess/us_client.h"
#include "../../../../data_plane/logic/remote/pytorch_multiprocess/us_server.h"
#include <iostream>
#include <netinet/in.h>
#include <unistd.h>

#include "../../../interfaces/intrusive/imonarch.h"

void handle_remote_request(IMonarch *data_plane, int *res, int *return_value_t,
                           int sock);

#endif // THESIS_US_SERVER_H
