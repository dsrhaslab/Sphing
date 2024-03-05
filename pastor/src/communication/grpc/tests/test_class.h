
#if defined(INCLUDE_REMOTE)
BootstrapClient *run_ephemeral_client(const std::string &c_server_addr,
                                      const std::string &type,
                                      int number_of_workers, int world_size,
                                      bool return_names);
void run_instance(BootstrapClient *ec, const std::string &c_server_addr,
                  const std::string &dp_server_addr);
void run_instance_tf(BootstrapClient *ec, const std::string &c_server_addr,
                     const std::string &dp_server_addr);
void run_instance_pytorch(int rank, BootstrapClient *ec,
                          const std::string &c_server_addr,
                          const std::string &dp_server_addr);
void run_instance(int rank, BootstrapClient *ec,
                  const std::string &c_server_addr,
                  const std::string &dp_server_addr);
#endif