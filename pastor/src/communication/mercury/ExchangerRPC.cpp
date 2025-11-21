#include "ExchangerRPC.h"
#include "mercury_messaging.h"
#include "ExchangerState.h"

#include <cassert>
#include <mercury_macros.h>
#include <mercury_types.h>
#include <pthread.h>
#include <thread>

#ifndef _debug_write
#define _debug_write(msg) ExchangerRPC::debug_logger->_write(std::string("[ExchangerRPC]: ") + msg)
#endif

Logger *ExchangerRPC::debug_logger;

ExchangerRPC::ExchangerRPC(Mercury_Engine* mercury_engine, Logger *debug_logger_) {

    ExchangerRPC::debug_logger = debug_logger_;

    this->mercury_engine = mercury_engine;

    this->hg_id = MERCURY_REGISTER(
        mercury_engine->hg_class,
        "exchanger_rpc",
        exchanger_rpc_in_t,
        exchanger_rpc_out_t,
        ExchangerRPC::rpc_call);

    _debug_write("RPC Registered");
}

ExchangerRPC::~ExchangerRPC() {
    HG_Deregister(this->mercury_engine->hg_class, this->hg_id);
    _debug_write("RPC Deregistered");
}

ssize_t ExchangerRPC::run_RPC(const std::string &self_ip, const std::string &worker, FileInfo *fi, uint32_t offset, uint64_t requested_size, char *result) {

    hg_addr_t worker_addr;
    std::string addr = std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE +
                    worker + ":" + std::to_string(PORT);
    mercury_engine->address_lookup(addr.c_str(), &worker_addr);

    /* create handle to represent this rpc operation */
    hg_handle_t handle;
    hg_return_t ret;
    ret = mercury_engine->create_hg_handler(worker_addr, this->hg_id, &handle);
    assert(ret == HG_SUCCESS);

    ExchangerState *state = new ExchangerState(handle);

    state->in.filename = fi->get_name().c_str();
    state->in.offset = offset;
    state->in.requested_size = requested_size;

    /* register buffer for rdma/bulk access by server */
    ret = mercury_engine->create_bulk_hg_handler(
        result,
        state->in.requested_size,
        HG_BULK_WRITE_ONLY,
        &state->in.bulk_handle
    );
    assert(ret == HG_SUCCESS);
    state->bulk_handle = state->in.bulk_handle;

    /*_debug_write(self_ip + ": Send_Exchange_Request - Sent Bulk Transfer for file " + state->in.filename + 
        " at offset " + std::to_string(state->in.offset) + " of size " + std::to_string(state->in.requested_size) + " to worker " + worker);*/

    ret = HG_Forward(handle, ExchangerRPC::rpc_callback, state, &state->in);
    assert(ret == HG_SUCCESS);

    pthread_mutex_lock(&state->done_mutex);
    while (!state->cond) {
        pthread_cond_wait(&state->done_cond, &state->done_mutex);
    }
    pthread_mutex_unlock(&state->done_mutex);

    mercury_engine->address_free(worker_addr);

    /* decode response */
    state->Get_Output();
    ssize_t r = state->out.ret;

    _debug_write(self_ip + ": Send_Exchange_Request - FINISHED Bulk Transfer for file " + state->in.filename + 
        " at offset " + std::to_string(state->in.offset) + " of size " + std::to_string(state->in.requested_size) + " to worker " + worker + 
        " with output " + std::to_string(state->out.ret));

    /*printf("Message recv: %s\n", result);*/

    delete state;

    return r;
}

hg_return_t ExchangerRPC::sender(hg_handle_t handle) {

    MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
    /* create bulk_state for callbacks (needed to free after transfer) */
    ExchangerState *state = new ExchangerState(handle);
    assert(state);

    hg_return_t ret;
    ssize_t file_size;
    int offset, requested_size;

    state->Get_Input();

    std::string file(state->in.filename);
    offset = state->in.offset;
    requested_size = state->in.requested_size;

    state->buffer = calloc(1, requested_size * sizeof(char));
    file_size = singleton->policy->get_file(file, offset, requested_size, (char *)state->buffer);
    /*state->out.ret = 64;
    snprintf((char *) state->buffer, state->out.ret, "Test Test Testing Let's Go");
    printf("Message sent: %s\n", state->buffer);*/
    /* register local target buffer for bulk access */
    if (file_size <= 0) {
        state->out.ret = 0;
        ret = HG_Respond(state->handle, NULL, NULL, &state->out);
        assert(ret == HG_SUCCESS);
        /* clean up resources consumed by this rpc */
        delete state;
        return ret;
    } else {
        state->out.ret = file_size;
    }

    const struct hg_info *hgi;
    hgi = HG_Get_info(handle);
    assert(hgi);

    _debug_write("Sender to worker " + Mercury_Engine::addr_to_string(hgi->hg_class, hgi->addr) + 
        " — file " + file + " at offset " + std::to_string(offset) + " of size " + 
        std::to_string(requested_size) + " with return " + std::to_string(state->out.ret));

    /* register buffer for rdma/bulk access by server */
    ret = HG_Bulk_create(hgi->hg_class,
        1, &state->buffer, &state->out.ret, HG_BULK_READ_ONLY,
        &state->bulk_handle);
    assert(ret == HG_SUCCESS);

    ret = HG_Bulk_transfer(hgi->context, ExchangerRPC::rpc_bt_callback, state, HG_BULK_PUSH,
                            hgi->addr, state->in.bulk_handle, 0, state->bulk_handle,
                            0, state->out.ret, HG_OP_ID_IGNORE);
    assert(ret == HG_SUCCESS);

    //_debug_write("Bulk Transfer call survived");

    return HG_SUCCESS;

    /* Main progress will cleanup its structures through the cb's args */
    /* This is due to sharing the same context that was caught by HG_Trigger */
}

hg_return_t ExchangerRPC::rpc_call(hg_handle_t handle) {

    //_debug_write("Triggered Exchanger Handler");

    //auto sender = std::thread(&ExchangerRPC::sender, handle);

    //sender.detach();

    sender(handle);

    return HG_SUCCESS;
}

/* callback triggered upon receipt of rpc response */
hg_return_t ExchangerRPC::rpc_callback(const struct hg_cb_info* info) {
    
    hg_return_t ret;
    assert(info->ret == HG_SUCCESS);

    ExchangerState* exchanger_state = (ExchangerState*)info->arg;

    _debug_write("Got response");

    pthread_mutex_lock(&exchanger_state->done_mutex);
    exchanger_state->cond = true;
    pthread_cond_signal(&exchanger_state->done_cond);
    pthread_mutex_unlock(&exchanger_state->done_mutex);

    return HG_SUCCESS;
}

hg_return_t ExchangerRPC::rpc_bt_callback(const struct hg_cb_info* info) {

    if (info->ret != HG_SUCCESS) {
        _debug_write("Bulk Transfer returned with error: " + std::to_string(info->ret));
    }
    hg_return_t ret;

    ExchangerState *state = (ExchangerState *)info->arg;
    _debug_write("Finished Sending File with ret " + std::to_string(state->out.ret));

    ret = HG_Respond(state->handle, NULL, NULL, &state->out);
    assert(ret == HG_SUCCESS);

    /* clean up resources consumed by this rpc */
    delete state;

    return ret;
}