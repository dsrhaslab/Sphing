#include "src/communication/mercury/mercury_messaging.h"
#include <thread>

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

    FileInfo *fi = new FileInfo("/tmp/tmp", 1, 0, false);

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