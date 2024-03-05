#if defined(INCLUDE_REMOTE)
#include "us_server_grpc.h"

void handle_remote_request(IMonarch *data_plane, int *res, int *return_value_t,
                           int sock) {
  USClient::bind_info bi{};
  *res = ::read(sock, &bi, sizeof(bi));
  if (*res != sizeof(struct USClient::bind_info)) {
    std::cerr << "Failed to receive client bind info: " << strerror(errno)
              << std::endl;
    close(sock);
    return;
  }

  data_plane = IMonarch::get_instance(bi.rank, bi.group, bi.c_server_addr,
                                      bi.dp_server_addr);

  // Send ack to unblock
  bind_reply br{};
  br.ok = 0;
  *return_value_t = ::write(sock, &br, sizeof(br));
  if (*return_value_t != sizeof(struct bind_reply)) {
    std::cerr << "Failed to send bind reply confirmation: " << strerror(errno)
              << std::endl;
    exit(1);
  }
}
#endif