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

    /*int fd = open("/tmp/tmp", O_CREAT | O_RDWR | O_TRUNC);
    write(fd, buffer, 64);*/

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

    FileInfo *fi = new FileInfo("/tmp/tmp", 64, 0, true);
    MetadataContainerService<FileInfo> *metadata = new MetadataContainerService<FileInfo>();
    metadata->add_entry(0, fi);
    policy->set_metadata_container(metadata); 
    MercuryMessaging *singleton = MercuryMessaging::Get_Instance(self_ip, workers, policy, logger);

    singleton->updater(policy);
    singleton->exchanger(workers, self_ip, policy);
    std::thread tid[30];
    singleton->inform_placement_to_workers(workers, self_ip, fi);
    for (int i = 0; i < 30; i++) {
        tid[i] = std::thread(&MercuryMessaging::send_exchange_request, singleton, server_ip, fi, buffer, 0, 64, logger);
    }
    for (int i = 0; i < 30; i++) {
        tid[i].join();
    }

    delete logger;
    delete fi;
}