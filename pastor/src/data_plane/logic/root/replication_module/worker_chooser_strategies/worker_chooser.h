#ifndef WORKER_CHOOSER_NAIVE_H
#define WORKER_CHOOSER_NAIVE_H

#include "choose_random_worker.h"
#include "choose_first_worker.h"
#include "src/helpers/logger.h"
#include "src/data_plane/logic/metadata/file_info.h"
#include <map>
#include <string>
#include <vector>

class WorkerChooser {
public:
    virtual std::string choose_worker_for_file(
        std::vector<std::string> &worker_vector
    ) = 0;
};

#endif // WORKER_CHOOSER_NAIVE_H