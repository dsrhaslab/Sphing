#ifndef __MERCURY_ENGINE_H
#define __MERCURY_ENGINE_H

#include "src/communication/messaging.h"
#include <assert.h>
#include <cstdlib>
#include <mercury.h>
#include <mercury_config.h>
#include <mercury_core_types.h>
#include <mercury_macros.h>
#include <mercury_proc_string.h>
#include <mercury_types.h>
#include <sys/types.h>

class Mercury_Engine {

  public:
    Mercury_Engine(const std::string &full_mercury_address, hg_bool_t listen, Logger *debug_logger);
    Mercury_Engine() = default;

    ~Mercury_Engine();

    /* dedicated thread function to drive Mercury progress */
    static void* hg_progress_fn(void* foo);

    void print_self_addr(void);
    void address_free(hg_addr_t address);

    static Logger *debug_logger;

    hg_return_t address_lookup(const char* server_address_string, hg_addr_t* hg_server_address);
    hg_return_t create_hg_handler(hg_addr_t hg_server_address, hg_id_t hg_id, hg_handle_t* handle);
    hg_return_t create_bulk_hg_handler(void* data, hg_size_t size, uint8_t flags, hg_bulk_t* bulk_handle);
    const char *addr_to_string(hg_addr_t addr);
    static const char *addr_to_string(hg_class_t *hg_class, hg_addr_t addr);

    hg_context_t* hg_context;
    hg_class_t*   hg_class;

  private:
    pthread_t hg_progress_tid;
};

#endif // __MERCURY_ENGINE_H
