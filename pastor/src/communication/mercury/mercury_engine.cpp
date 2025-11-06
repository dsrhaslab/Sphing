#include "mercury_engine.h"

#include <aio.h>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <mercury.h>
#include <mercury_bulk.h>
#include <mercury_config.h>
#include <mercury_core_types.h>
#include <mercury_macros.h>
#include <mercury_types.h>
#include <na.h>
#include <na_types.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/types.h>
#include <unistd.h>

// Mercury_Engine* Mercury_Engine::mercury_engine_ = nullptr;

static bool hg_progress_shutdown_flag = false;
Logger *Mercury_Engine::debug_logger;

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[MercuryEngine]: ") + msg)
#endif

Mercury_Engine::Mercury_Engine(const std::string &full_mercury_address, hg_bool_t listen, Logger *debug_logger) {

    this->debug_logger = debug_logger;

    _debug_write("Constructor of string: " + full_mercury_address);

    struct hg_init_info hg_init_info_ = HG_INIT_INFO_INITIALIZER;

    hg_init_info_.request_post_init = 102400;
    //hg_init_info_.multi_recv_copy_threshold = 1;
    //hg_init_info_.request_post_incr = 2048;
    //hg_init_info_.stats = true;

    this->hg_class = HG_Init_opt2(full_mercury_address.c_str(), listen, HG_VERSION(2,4), &hg_init_info_);

    assert(this->hg_class);

    this->hg_context = HG_Context_create(this->hg_class);

    assert(this->hg_context);

    _debug_write("Created class and context");

    int ret = pthread_create(&this->hg_progress_tid, NULL, this->hg_progress_fn, this->hg_context);

    assert(ret == 0);
}

Mercury_Engine::~Mercury_Engine() {
    int ret;

    /* tell progress thread to wrap things up */
    hg_progress_shutdown_flag = true;

    /* wait for it to shutdown cleanly */
    ret = pthread_join(this->hg_progress_tid, NULL);
    assert(ret == 0);
    (void)ret;

    HG_Context_destroy(this->hg_context);

    HG_Finalize(this->hg_class);

    _debug_write("Terminate Engine");

    return;
}

void Mercury_Engine::address_free(hg_addr_t address) {
    hg_return_t ret;

    ret = HG_Addr_free(this->hg_class, address);
    assert(ret == HG_SUCCESS);
    return;
}

void* Mercury_Engine::hg_progress_fn(void* foo) {

    hg_return_t  ret;
    unsigned int actual_count;
    (void)foo;

    // very weird line from example code used here
    //  TODO better understand utilization
    hg_context_t* hg_context = (hg_context_t*)foo;

    while (!hg_progress_shutdown_flag) {
        do {
            ret = HG_Trigger(hg_context, 0, 1, &actual_count);
        } while ((ret == HG_SUCCESS) && actual_count && !hg_progress_shutdown_flag);
        if (!hg_progress_shutdown_flag) {
            HG_Progress(hg_context, 10);
        }
    }

    _debug_write("Terminated Progress Thread");

    return (NULL);
}

const char *Mercury_Engine::addr_to_string(hg_class_t *hg_class, hg_addr_t addr) {
    hg_return_t ret;
    hg_size_t buf_size = 64;
    char *buf = (char *) malloc(sizeof(char)*buf_size);
    ret = HG_Addr_to_string(hg_class, buf, &buf_size, addr);
    assert(ret == HG_SUCCESS);
    return buf;
}

const char *Mercury_Engine::addr_to_string(hg_addr_t addr) {
    hg_return_t ret;
    hg_size_t buf_size = 64;
    char *buf = (char *) malloc(sizeof(char)*buf_size);
    ret = HG_Addr_to_string(this->hg_class, buf, &buf_size, addr);
    assert(ret == HG_SUCCESS);
    return buf;
}

void Mercury_Engine::print_self_addr(void) {
    hg_return_t ret;
    hg_addr_t   addr;
    char        buf[64]  = {'\0'};
    hg_size_t   buf_size = 64;

    ret = HG_Addr_self(hg_class, &addr);
    assert(ret == HG_SUCCESS);
    (void)ret;

    ret = HG_Addr_to_string(hg_class, buf, &buf_size, addr);
    assert(ret == HG_SUCCESS);
    (void)ret;

    _debug_write("Address: " + buf);

    ret = HG_Addr_free(hg_class, addr);
    assert(ret == HG_SUCCESS);
    (void)ret;

    return;
}

hg_return_t Mercury_Engine::address_lookup(const char* server_address_string, hg_addr_t* hg_server_address) {
    return HG_Addr_lookup2(this->hg_class, server_address_string, hg_server_address);
}

hg_return_t Mercury_Engine::create_hg_handler(
    hg_addr_t    server_address,
    hg_id_t      hg_id,
    hg_handle_t* handle) {

    /* create handle to represent a rpc operation */
    return HG_Create(this->hg_context, server_address, hg_id, handle);
}

hg_return_t Mercury_Engine::create_bulk_hg_handler(void* data, hg_size_t size, uint8_t flags, hg_bulk_t* bulk_handle) {
    return HG_Bulk_create(
        this->hg_class,
        1,
        &data,
        &size,
        flags,
        bulk_handle);
}
