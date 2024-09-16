#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#if defined(INCLUDE_GRPC)
#include "grpc/control_plane/controller_service_impl.h"
#include "grpc/control_plane/remote/async_server.h"
#include "grpc/data_plane/bootstrap_client.h"
#include "grpc/data_plane/remote_stage_builder.h"
#elif defined(INCLUDE_MERCURY)
#include "mercury/mercury_messaging.h"
// add mercury includes
#elif defined(INCLUDE_TCP)
#include "tcp/tcp_messaging.h"
#endif

#endif // COMMUNICATION_H