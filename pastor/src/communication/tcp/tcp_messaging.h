#ifndef TCP_MESSAGING_H
#define TCP_MESSAGING_H

#include "../messaging.h"

class TcpMessaging : public Messaging {
public:
  std::string self_ip;
  std::vector<std::string> workers_ip;
  //Logger *debug_logger;

  void updater(Policy *policy);
  void exchanger(std::vector<std::string> workers_ip, std::string self_ip,
                 Policy *policy);
  void sender(int client, std::string self_ip, std::string file, int offset,
              int size, Policy *policy);
  ssize_t send_exchange_request(std::string worker, FileInfo *fi, char *result,
                                uint64_t offset, size_t requested_size,
                                Logger *debug_logger);
  void inform_placement_to_workers(std::vector<std::string> workers_ip,
                                   std::string self_ip, FileInfo *fi);

  virtual void debug_write(const std::string &msg);

  TcpMessaging(std::string self_ip, std::vector<std::string> workers_ip, Logger *debug_logger);
};

#endif // TCP_MESSAGING_H