#include "tcp_messaging.h"
#include <arpa/inet.h>
#include <iostream>
#include <mutex>
#include <netdb.h>
#include <sys/socket.h>
#include <thread>

#define UPDATER_PORT 50051
#define EXCHANGER_PORT 50052

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[TcpMessaging, ") + self_ip + "] " + msg)
#endif

void TcpMessaging::updater(Policy *policy) {
  if (!policy->receives_updates())
    return;
  int num_workers = workers_ip.size();
  int server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

  if (server_socket == -1) {
    std::cout << "Failed to create socket descriptor. " << strerror(errno)
              << std::endl;
    return;
  }

  struct sockaddr_in client_address;
  int c_size = sizeof(client_address);
  struct sockaddr_in address;
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = inet_addr(self_ip.c_str());
  address.sin_port = htons(UPDATER_PORT);

  std::mutex map_mutex;

  if (bind(server_socket, (struct sockaddr *)&address, sizeof(address)) < 0) {
    std::cout << "Failed to bind socket! " << strerror(errno) << std::endl;
    return;
  }

  if (listen(server_socket, num_workers) < 0) {
    std::cout << "Failed to listen on socket! " << strerror(errno) << std::endl;
    exit(EXIT_FAILURE);
  }

  while (1) {
    int client = accept(server_socket, (struct sockaddr *)&client_address,
                        (socklen_t *)&c_size);

    // receive updates from workers -> isto já é próprio da estratégia do
    // DistMonarch tho...
    {
      std::unique_lock<std::mutex> lock(map_mutex);
      uint32_t ntw_size;

      int received_size = recv(client, &ntw_size, sizeof(uint32_t), 0);
      int sz = ntohl(ntw_size);
      char fl[sz];
      received_size = recv(client, fl, sz, 0);
      std::string file(fl);
      file = file.substr(0, received_size);

      received_size = recv(client, &ntw_size, sizeof(uint32_t), 0);
      sz = ntohl(ntw_size);
      char wrker[sz];
      received_size = recv(client, wrker, sz, 0);
      std::string worker(wrker);
      worker = worker.substr(0, received_size);

      // update known workers and files
      policy->update(worker, file);
      _debug_write("Receiver " + self_ip + " was informed of placement of file " + 
                                  file + " from worker " + worker);
    }

    close(client);
  }
}

void TcpMessaging::exchanger(std::vector<std::string> workers_ip,
                             std::string self_ip, Policy *policy) {
  int num_workers = workers_ip.size();
  int server_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

  if (server_socket == -1) {
    std::cout << "Failed to create socket descriptor. " << strerror(errno)
              << std::endl;
    return;
  }

  struct sockaddr_in client_address;
  int c_size = sizeof(client_address);
  struct sockaddr_in address;
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = inet_addr(self_ip.c_str());
  address.sin_port = htons(EXCHANGER_PORT);

  if (bind(server_socket, (struct sockaddr *)&address, sizeof(address)) < 0) {
    std::cout << "Failed to bind socket! " << strerror(errno) << std::endl;
    return;
  }

  if (listen(server_socket, num_workers) < 0) {
    std::cout << "Failed to listen on socket! " << strerror(errno) << std::endl;
    exit(EXIT_FAILURE);
  }

  while (1) {
    int client = accept(server_socket, (struct sockaddr *)&client_address,
                        (socklen_t *)&c_size);

    if (client == -1) {
      _debug_write("Error: accept_exchanger " + strerror(errno));
      continue;
    }

    struct linger so_linger;
    so_linger.l_onoff = 1;
    so_linger.l_linger = 30;

    uint32_t ntw_offset, ntw_size, ntw_msg_size;
    int offset, size, msg_size;

    int received_size = recv(client, &ntw_offset, sizeof(uint32_t), 0);
    offset = ntohl(ntw_offset);
    received_size = recv(client, &ntw_size, sizeof(uint32_t), 0);
    size = ntohl(ntw_size);
    received_size = recv(client, &ntw_msg_size, sizeof(uint32_t), 0);
    msg_size = ntohl(ntw_msg_size);

    char buff[msg_size];
    received_size = recv(client, buff, msg_size, 0);

    std::string file = std::string(buff);
    file = file.substr(0, received_size);

    std::string debug_message = self_ip + ": received request for file " + file + " with offset " + 
                                std::to_string(offset) + " and size " + std::to_string(size) + " from worker " + inet_ntoa(client_address.sin_addr);

    _debug_write(debug_message);

    // auto *fi = metadata_container->get_metadata(file);

    auto sender = std::thread(&TcpMessaging::sender, this, client, self_ip,
                              file, offset, size, policy);
    sender.detach();
  }
}

void TcpMessaging::sender(int client, std::string self_ip, std::string file,
                          int offset, int size, Policy *policy) {
  char *buf = (char *) malloc(sizeof(char) * size);
  auto r = policy->get_file(file, offset, size, buf);
  std::string debug_message = self_ip + ": Created File Sender: " + file + 
                              " offset " + std::to_string(offset) + " and size " + std::to_string(size);
  _debug_write(debug_message);

  ssize_t sent = -1;
  if (r > 0)
    sent = send(client, buf, r, 0);
  else {
    debug_message = self_ip + ": Tried reading " + std::to_string(size) + " from " + file +
                    " on offset " + std::to_string(offset) + " and read " + std::to_string(r) + " characters.";
    _debug_write(debug_message);
  }

  shutdown(client, SHUT_WR);
  for (;;) {
    ssize_t res = recv(client, buf, size, 0);
    if (res < 0) {
      _debug_write("Error: reading " + strerror(errno));
    }
    if (!res)
      break;
  }
  close(client);
  free(buf);
}

ssize_t TcpMessaging::send_exchange_request(std::string worker, FileInfo *fi,
                                            char *result, uint64_t offset,
                                            size_t requested_size,
                                            Logger *debug_logger) {
  //std::cout << "TcpMessaging::send_exchange_request" << std::endl;
  int client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

  if (client < 0) {
    _debug_write("error creating socket - send_exchange_request: " + strerror(errno));
    // std::cout << "Error creating socket - send_exchange_request" <<
    // std::endl;
    return -1;
  }

  struct sockaddr_in server_addr;
  server_addr.sin_family = AF_INET;
  server_addr.sin_addr.s_addr = inet_addr(worker.c_str());
  server_addr.sin_port = htons(EXCHANGER_PORT);

  if (connect(client, (struct sockaddr *)&server_addr, sizeof(server_addr)) ==
      0) {

    int path_size = fi->get_name().size();
    uint32_t network_path_size = htonl(fi->get_name().size());
    uint32_t network_size = htonl(requested_size);
    uint32_t network_offset = htonl(offset);

    send(client, &network_offset, sizeof(uint32_t), 0);
    send(client, &network_size, sizeof(uint32_t), 0);
    send(client, &network_path_size, sizeof(uint32_t), 0);
    send(client, fi->get_name().c_str(), path_size, 0);

    int total = 0;
    int count;

    while (total < requested_size &&
           (count = recv(client, result + total, requested_size - total,
                         MSG_WAITALL)) > 0) {
      total += count;
    }
    close(client);

    _debug_write(self_ip + ": reading from " +
      worker + " file " + fi->get_name() +
      " with offset:" + std::to_string(offset) +
      " and size:" + std::to_string(requested_size));

    if (total == requested_size) {
      return requested_size;
    } else {
      std::string debug_message = "total " + std::to_string(total) + 
                                  " not equal to requested_size - send_exchange_request, selfip " + self_ip + 
                                  "; worker " + worker + " ; file " + fi->get_name() + 
                                  "; offset " + std::to_string(offset) + "; size " + std::to_string(requested_size) + 
                                  " - " + strerror(errno);
      _debug_write(debug_message);
      return -2;
    }
  }
  close(client);
  perror("connecting to client - send_exchange_request");
  return -1;
}

void TcpMessaging::inform_placement_to_workers(
    std::vector<std::string> workers_ip, std::string self_ip, FileInfo *fi) {
    //std::cout << "TcpMessaging::inform_placement_to_workers" << std::endl;
  for (std::string worker_ip : workers_ip) {
    int client = socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0) {
      _debug_write("Error creating socket: " + strerror(errno));
      exit(1);
    }
    int port_server = UPDATER_PORT;
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = inet_addr(worker_ip.c_str());
    server_addr.sin_port = htons(port_server);

    // MODULAR: cliente anuncia que tem o ficheiro aos outros workers
    if (connect(client, (struct sockaddr *)&server_addr, sizeof(server_addr)) ==
        0) {
      int size = strlen(fi->get_name().c_str());
      uint32_t network_msg_size = htonl(size);
      send(client, (const char *)&network_msg_size, sizeof(uint32_t), 0);
      send(client, fi->get_name().c_str(), size, 0);

      size = strlen(self_ip.c_str());
      network_msg_size = htonl(size);
      send(client, (const char *)&network_msg_size, sizeof(uint32_t), 0);
      send(client, self_ip.c_str(), size, 0);
      std::string debug_message = "Sender " + self_ip + " informs the placement of file " 
      + fi->get_name() + " to worker " + worker_ip;
      _debug_write(debug_message);
    } else {
      _debug_write("Error connecting to worker: " + worker_ip + " - " + strerror(errno));
    }
    close(client);
  }
}

TcpMessaging::TcpMessaging(std::string self_ip_,
                           std::vector<std::string> workers_ip_,
                           Logger *debug_logger_) {
  self_ip = self_ip_;
  workers_ip = workers_ip_;
  debug_logger = debug_logger_;
}
