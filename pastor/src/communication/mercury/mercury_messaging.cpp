#include "mercury_messaging.h"
#include "mercury_rpc.h"
#include <arpa/inet.h>
#include <iostream>
#include <mutex>
#include <netdb.h>
#include <thread>

#define UPDATER_PORT 50051
#define EXCHANGER_PORT 50052

void MercuryMessaging::updater(Policy *policy) {
    if (!policy->receives_updates())
        return;

    rpc_listener_init(HG_TRUE, "verbs://" + self_ip + std::to_string(UPDATER_PORT), 
                      rpc_register_updater);

    /* possibly start a wait for a shutdown notice, would require retrieving the register boilerplate out */
}

void MercuryMessaging::exchanger(std::vector<std::string> workers_ip, std::string self_ip,
                Policy *policy) {
    
    rpc_listener_init(HG_TRUE, "verbs://" + self_ip + std::to_string(EXCHANGER_PORT), 
                      rpc_register_updater);

    /* possibly start a wait for a shutdown notice, would require retrieving the register boilerplate out */
}

void MercuryMessaging::sender(int client, std::string self_ip, std::string file, int offset,
            int size, Policy *policy) {

}

ssize_t MercuryMessaging::send_exchange_request(std::string worker, FileInfo *fi, char *result,
                            uint64_t offset, size_t requested_size,
                            Logger *debug_logger) {

}

void MercuryMessaging::inform_placement_to_workers(std::vector<std::string> workers_ip,
                                std::string self_ip, FileInfo *fi) {

}

MercuryMessaging::MercuryMessaging(std::string self_ip, std::vector<std::string> workers_ip) {
    self_ip = self_ip;
    workers_ip = workers_ip;
}