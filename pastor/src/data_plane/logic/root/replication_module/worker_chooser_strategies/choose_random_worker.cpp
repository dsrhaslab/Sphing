#include "choose_random_worker.h"

std::string ChooseRandomWorker::choose_worker_for_file(
    std::vector<std::string> &worker_vector
) 
{
    return worker_vector.at(std::rand() % worker_vector.size());
}