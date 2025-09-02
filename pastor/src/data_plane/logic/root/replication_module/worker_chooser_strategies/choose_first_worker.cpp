#include "choose_first_worker.h"

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[ChooseFirstWorker] ") + msg)
#endif

std::string ChooseFirstWorker::choose_worker_for_file(
    std::vector<std::string> &worker_vector
) 
{
    _debug_write("Choosing Worker");
    return worker_vector.at(0);
}

ChooseFirstWorker::ChooseFirstWorker(Logger *debug_logger_) {
    debug_logger = debug_logger_;
}