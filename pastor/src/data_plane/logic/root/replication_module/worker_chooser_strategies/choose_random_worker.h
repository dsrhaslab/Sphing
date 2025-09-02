#ifndef CHOOSE_RANDOM_WORKER_NAIVE_H
#define CHOOSE_RANDOM_WORKER_NAIVE_H

#include "src/helpers/logger.h"
#include "src/data_plane/logic/metadata/file_info.h"
#include "worker_chooser.h"
#include <map>
#include <string>
#include <vector>
#include <random>

class ChooseRandomWorker : public WorkerChooser {
public:
    ChooseRandomWorker::ChooseRandomWorker(Logger *debug_logger_);
    std::string choose_worker_for_file(
        std::vector<std::string> &worker_vector
    );
};

#endif // CHOOSE_RANDOM_WORKER_NAIVE_H