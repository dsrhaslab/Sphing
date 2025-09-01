#include "choose_first_worker.h"

std::string ChooseFirstWorker::choose_worker_for_file(
    std::vector<std::string> &worker_vector
) 
{
    return worker_vector.at(0);
}