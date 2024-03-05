#include "us_client_grpc.h"

//#if defined(INCLUDE_REMOTE)
void USClient_gRPC::bind(int rank, const std::string &group,
                         const std::string &c_server_addr,
                         const std::string &dp_server_addr, int sock) {
  bind_info bi{};
  bi.rank = rank;
  strcpy(bi.group, group.c_str());
  strcpy(bi.c_server_addr, c_server_addr.c_str());
  strcpy(bi.dp_server_addr, dp_server_addr.c_str());

  int return_value_t = ::write(sock, &bi, sizeof(struct bind_info));

  if (return_value_t != sizeof(struct bind_info)) {
    std::cerr << "Failed to send bind info: " << strerror(errno) << std::endl;
    close(sock);
    exit(1);
  }

  USServer::bind_reply br{};
  return_value_t = ::read(sock, &br, sizeof(br));
  if (return_value_t != sizeof(struct USServer::bind_reply)) {
    std::cerr << "Failed to receive server bind reply: " << strerror(errno)
              << std::endl;
    close(sock);
    exit(1);
  }
}
//#endif