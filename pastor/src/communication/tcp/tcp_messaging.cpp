#include "tcp_messaging.h"
#include <arpa/inet.h>
#include <iostream>
#include <mutex>
#include <netdb.h>
#include <sys/socket.h>
#include <thread>

#define UPDATER_PORT 50051
#define EXCHANGER_PORT 50052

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
    }

    close(client);
  }
}

void TcpMessaging::exchanger(std::vector<std::string> workers_ip,
                             std::string self_ip) {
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

    char buf[size];
    std::string file = std::string(buff);
    file = file.substr(0, received_size);

    // auto *fi = metadata_container->get_metadata(file);

    auto sender = std::thread(&TcpMessaging::sender, this, client, self_ip,
                              file, offset, size);
    sender.detach();
  }
}

void TcpMessaging::sender(
    int client, std::string self_ip, std::string file, int offset,
    int size) { // TODO: isto tem cenas que têm de passar para a estratégia
  auto *fi = metadata_container->get_metadata(file);
  auto m_pread = (libc_pread_t)dlsym(RTLD_NEXT, "pread");
  ssize_t r;
  int fd;
  char buf[size];

  if (fcntl(fi->get_file_descriptor(fi->get_storage_level()), F_GETFD) == 0) {
    fd = fi->get_file_descriptor(fi->get_storage_level());
    r = m_pread(fi->get_file_descriptor(fi->get_storage_level()), buf, size,
                static_cast<off_t>(offset));
  } else {
    auto level = fi->get_storage_level();
    get_fs_driver(level)->open_descriptor(fi, O_RDONLY, false, true);
    fd = fi->get_file_descriptor(level);
    r = m_pread(fd, buf, size, static_cast<off_t>(offset));
    get_fs_driver(level)->close_descriptor(fi, true);
  }

  ssize_t sent = -1;
  if (r > 0) {
    sent = send(client, buf, r, 0);
  } else {
    std::cout << self_ip << " tried reading " << size << " from "
              << fi->get_name() << " on offset " << offset << "and read" << r
              << " characters." << std::endl;
  }

  shutdown(client, SHUT_WR);

  ssize_t res = recv(client, buf, size, 0);
  while (res > 0) {
    res = recv(client, buf, size, 0);
  }
  if (res < 0) {
    perror("reading");
    exit(EXIT_FAILURE);
  }

  close(client);
}

ssize_t TcpMessaging::send_exchange_request(std::string worker, FileInfo *fi,
                                            char *result, uint64_t offset,
                                            size_t requested_size,
                                            Logger *debug_logger) {
  int client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

  if (client < 0) {
    std::cout << "Error creating socket - send_exchange_request" << std::endl;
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

    if (total == requested_size) {
      if (debug_logger->is_activated())
        debug_logger->_write(
            "Tried to read from offset: " + std::to_string(offset) +
            " which goes beyound file size: " +
            std::to_string(fi->_get_size()) + " name: " + fi->get_name());
      return requested_size;
    } else
      return -2;
  }

  return -1;
}

void TcpMessaging::inform_placement_to_workers(
    std::vector<std::string> workers_ip, std::string self_ip, FileInfo *fi) {
  for (std::string worker_ip : workers_ip) {
    int client = socket(AF_INET, SOCK_STREAM, 0);
    if (client < 0) {
      std::cout << "Error creating socket" << std::endl;
      exit(1);
    }
    int port_server = 50051;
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
      // std::cout << "Sender " << data_plane_->self_ip << " anuncia que tem o
      // ficheiro" << fi->get_name() << "." << std::endl << std::flush;
    }
    close(client);
  }
}

FileSystemDriver *TcpMessaging::get_fs_driver(int level) {
  auto *driver = (*storage_hierarchical_matrix)[*matrix_index][level];
  if (driver->alloc_type()) {
    return (FileSystemDriver *)(((AllocableDataStorageDriver *)driver)
                                    ->get_base_storage_driver());
  }
  return (FileSystemDriver *)driver;
}

TcpMessaging::TcpMessaging(
    std::string self_ip, std::vector<std::string> workers_ip,
    std::vector<std::vector<DataStorageDriver *>> *storage_hierarchical_matrix,
    MetadataContainerService<FileInfo> *metadata_container, int *matrix_index) {
  self_ip = self_ip;
  workers_ip = workers_ip;
  storage_hierarchical_matrix = storage_hierarchical_matrix;
  matrix_index = matrix_index;
  metadata_container = metadata_container;
}