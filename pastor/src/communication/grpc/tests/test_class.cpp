#if defined(INCLUDE_REMOTE)
void TestClass::run_instance(BootstrapClient *ec,
                             const std::string &c_server_addr,
                             const std::string &dp_server_addr) {
  auto *dpi = new IMonarch(1, 1);
  dpi->server_attach_init(ec->get_group(), c_server_addr, dp_server_addr);
  dpi->start();
  std::vector<std::string> values = ec->get_filenames();
  int i = 0;
  for (const std::string &v : values) {
    size_t size = dpi->get_file_size(v);
    std::cout << "reading: " << v << " ,size: " << size << " ,i: " << i << "\n";
    char buff[size];
    dpi->read(v, buff, 0, size);
    i++;
  }
}

void TestClass::run_instance_tf(BootstrapClient *ec,
                                const std::string &c_server_addr,
                                const std::string &dp_server_addr) {
  auto *dpi = IMonarch::get_instance(c_server_addr);
  dpi = IMonarch::get_instance(c_server_addr);
  std::vector<std::string> values = ec->get_filenames_full_path();
  std::cout << "List size: " << values.size() << " !!!!" << std::endl;
  int i = 0;
  for (const auto &v : values) {
    auto filename = dpi->decode_filename(v);
    long size = dpi->get_file_size(filename.data());
    std::cout << "reading: " << v << " ,size: " << size << " ,i: " << i << "\n";
    char buff[size];
    for (int j = 0; j <= size; j += 10000) {
      dpi->read(filename.data(), buff + j, j, 10000);
    }
    i++;
    // if(i % 100 == 0)
    // sleep(3);
  }
}

void TestClass::run_instance(int rank, BootstrapClient *ec,
                             const std::string &c_server_addr,
                             const std::string &dp_server_addr) {
  auto *dpi = new IMonarch(rank, 0);
  dpi->server_attach_init(ec->get_group(), c_server_addr, dp_server_addr);
  dpi->start();
  std::vector<int> values = ec->get_ids_from_rank(rank);
  std::cout << "List size: " << values.size() << " !!!!" << std::endl;
  int i = 0;
  for (auto v : values) {
    long size = dpi->get_file_size_from_id(v);
    int target = dpi->get_target_class_from_id(v);
    std::cout << "reading: " << v << " ,size: " << size << " ,i: " << i
              << " target:" << target << "\n";
    char buff[size];
    dpi->read_from_id(v, buff);
    i++;
  }
}

class thread_server {
public:
  void operator()() {
    auto *server = new USServer();
    server->start();
  }
};

void TestClass::run_instance_pytorch(int rank, BootstrapClient *ec,
                                     const std::string &c_server_addr,
                                     const std::string &dp_server_addr) {
  std::thread t_server((thread_server()));
  sleep(2);
  auto *cli = new USClient();
  cli->bind(rank, ec->get_group(), c_server_addr, dp_server_addr);
  std::vector<int> values = ec->get_ids_from_rank(rank);
  std::cout << "List size: " << values.size() << " !!!!" << std::endl;
  int i = 0;
  for (auto v : values) {
    size_t size = cli->prepare_transfer(v);
    int target = cli->get_target();
    std::cout << "reading: " << v << " ,size: " << size << " ,i: " << i
              << " target:" << target << "\n";
    char buff[size];
    cli->read(buff);
    i++;
  }
  t_server.join();
}

BootstrapClient *
TestClass::run_ephemeral_client(const std::string &c_server_addr,
                                const std::string &type, int number_of_workers,
                                int world_size, bool return_names) {

  auto *ec = new BootstrapClient(c_server_addr);
  ec->simple_request_session(type, world_size, number_of_workers, return_names);

  std::cout << "EphemeralClient retrieved ids" << std::endl;
  auto idx = ec->get_ids();
  for (auto &index : idx)
    std::cout << index << ",";
  std::cout << std::endl;

  for (int i = 0; i < world_size; i++) {
    auto idx0 = ec->get_ids_from_rank(i);
    std::cout << "Printing rank " << i << " list" << std::endl;
    for (auto &index : idx0)
      std::cout << index << ",";
    std::cout << std::endl;
  }
  return ec;
}
#endif