#include "src/communication/mercury/mercury_messaging.h"
#include <thread>
#include "src/data_plane/logic/root/distributed_policies/dist_monarch.h"
#include <boost/thread/shared_mutex.hpp>

int main(int argc, char const *argv[]) {

    if (argc < 4) {
        printf("Too few arguments <self_ip> <server_ip> <log_path>\n");
        return -1;
    }

    const std::string self_ip = argv[1];
    const std::string server_ip = argv[2];
    std::vector<std::string> workers = {self_ip , server_ip};
    char buffer[128];

    Logger *logger = new Logger();
    logger->configure_service(argv[3], 0);

    Mercury_Engine *engine = new Mercury_Engine(std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE + argv[1] + 
    ":" + std::to_string(PORT), HG_TRUE, logger);

    UpdaterRPC *updater_rpc = new UpdaterRPC(engine, logger);
    ExchangerRPC *exchanger_rpc = new ExchangerRPC(engine, logger);

    int fd = open("/tmp/tmp", O_CREAT | O_RDWR | O_TRUNC);
    write(fd, buffer, 64);

    DistMonarchPolicy *policy = new DistMonarchPolicy(
        self_ip, 
        workers, 
        new boost::shared_mutex, 
        new boost::shared_mutex, 
        new std::map<std::string, 
        std::pair<std::atomic_int, char *>>(), 
        logger, 
        new std::vector<std::vector<DataStorageDriver *>>(), 
        0, 
        1);

    MercuryMessaging::Get_Instance(self_ip, workers, policy, logger);

    FileInfo *fi = new FileInfo("/tmp/tmp", 64, 0, false);

    updater_rpc->run_RPC(workers, self_ip, fi);
    std::thread tid[30];
    for (int i = 0; i < 30; i++) {
        tid[i] = std::thread(&ExchangerRPC::run_RPC, exchanger_rpc, self_ip, server_ip, fi, 0, 64, buffer);
    }
    for (int i = 0; i < 30; i++) {
        tid[i].join();
    }

    delete engine;
    delete updater_rpc;
    delete exchanger_rpc;
    delete logger;
    delete fi;
}