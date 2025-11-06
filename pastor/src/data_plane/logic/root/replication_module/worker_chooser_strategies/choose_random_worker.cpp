#include "choose_random_worker.h"

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[ChooseRandomWorker] ") + msg)
#endif

std::string ChooseRandomWorker::choose_worker_for_file(
    std::vector<std::string> &worker_vector
) 
{
    /*_debug_write("Choosing Worker");*/
    return worker_vector.at(std::rand() % worker_vector.size());
}

ChooseRandomWorker::ChooseRandomWorker(Logger *debug_logger_) {
    debug_logger = debug_logger_;
}