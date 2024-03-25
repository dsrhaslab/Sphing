#ifndef COMMUNICATION_H
#define COMMUNICATION_H

//#if defined(INCLUDE_GRPC)
#include "grpc/control_plane/controller_service_impl.h"
#include "grpc/control_plane/remote/async_server.h"
#include "grpc/data_plane/remote/bootstrap_client.h"
#include "grpc/data_plane/remote/remote_stage_builder.h"
//#else if defined(INCLUDE_MERCURY)
// add mercury includes
//#endif

#endif // COMMUNICATION_H