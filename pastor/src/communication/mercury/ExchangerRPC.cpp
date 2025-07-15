#include "ExchangerRPC.h"
#include "mercury_messaging.h"
#include "ExchangerState.h"

#include <cassert>
#include <mercury_macros.h>
#include <mercury_types.h>
#include <pthread.h>

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[ExchangerRPC]: ") + msg)
#endif

ExchangerRPC::ExchangerRPC(Mercury_Engine* mercury_engine, Logger *debug_logger_) {

    this->debug_logger = debug_logger_;

    this->mercury_engine = mercury_engine;

    this->hg_id = MERCURY_REGISTER(
        mercury_engine->hg_class,
        "exchanger_rpc",
        exchanger_rpc_in_t,
        exchanger_rpc_out_t,
        ExchangerRPC::rpc_call);
}

ExchangerRPC::~ExchangerRPC() {
    HG_Deregister(this->mercury_engine->hg_class, this->hg_id);
}

ssize_t ExchangerRPC::run_RPC(const std::string &self_ip, const std::string &worker, FileInfo *fi, uint32_t offset, uint64_t requested_size, char *result) {

    hg_addr_t worker_addr;
    std::string addr = std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE +
                        worker + ":" + std::to_string(EXCHANGER_PORT);
    mercury_engine->address_lookup(addr.c_str(), &worker_addr);

    rpc_exchanger_in input;
    input.filename = (char *) malloc(sizeof(char)*(fi->get_name().length()+1));
    snprintf(input.filename, fi->get_name().length()+1, "%s", fi->get_name().c_str());
    input.offset = offset;
    input.requested_size = requested_size;

    /* create handle to represent this rpc operation */
    hg_handle_t handle;
    hg_return_t ret;
    ret = mercury_engine->create_hg_handler(worker_addr, this->hg_id, &handle);
    assert(ret == HG_SUCCESS);

    /* register buffer for rdma/bulk access by server */
    this->mercury_engine->create_bulk_hg_handler(
        (void **) &result,
        input.requested_size,
        HG_BULK_WRITE_ONLY,
        &input.bulk_handle
    );
    assert(ret == HG_SUCCESS);

    ExchangerState *exchanger_state = new ExchangerState();

    _debug_write(self_ip + ": Send_Exchange_Request - Sent Bulk Transfer for file " + input.filename + 
        " at offset " + std::to_string(input.offset) + " of size " + std::to_string(input.requested_size) + " to worker " + worker);

    ret = HG_Forward(handle, ExchangerRPC::rpc_callback, exchanger_state, &input);
    assert(ret == HG_SUCCESS);

    mercury_engine->address_free(worker_addr);

    pthread_cond_wait(&exchanger_state->done_cond, &exchanger_state->done_mutex);

    _debug_write(self_ip + ": Send_Exchange_Request - FINISHED Bulk Transfer for file " + input.filename + 
        " at offset " + std::to_string(input.offset) + " of size " + std::to_string(input.requested_size) + " to worker " + worker);

    // Lucena: Possible Error point considering if the filename does not reach the server correctly
    free(input.filename);

    return HG_SUCCESS;
}

hg_return_t ExchangerRPC::rpc_call(hg_handle_t handle) {

    MercuryMessaging *singleton = MercuryMessaging::Get_Instance();

    singleton->_debug_write(singleton->self_ip + "Triggered Exchanger Handler");

    /* create bulk_state for callbacks (needed to free after transfer) */
    ExchangerState *state = new ExchangerState(handle);
    assert(state);

    hg_return_t ret;
    int offset, size;

    /* decode input */
    ret = HG_Get_input(handle, &state->in);
    assert(ret == HG_SUCCESS);

    singleton->_debug_write(singleton->self_ip + ": Test of filename: " + state->in.filename);

    std::string file(state->in.filename);
    offset = state->in.offset;
    size = state->in.requested_size;

    singleton->_debug_write(singleton->self_ip + ": Sender — file " + file +
                                " at offset " + std::to_string(offset) + " of size " + std::to_string(size));

    state->buffer = calloc(1, size * sizeof(char));
    state->out.ret = singleton->policy->get_file(
        file, offset, size, (char *)state->buffer);

    if (size < state->out.ret) {
        state->out.ret = 0;
    } else {
        state->out.ret = state->in.requested_size;
    }

    /* register local target buffer for bulk access */
    const struct hg_info *hgi;
    hgi = HG_Get_info(handle);
    assert(hgi);

    /* register buffer for rdma/bulk access by server */
    ret = HG_Bulk_create(hgi->hg_class,
        1, &state->buffer, &state->out.ret, HG_BULK_READ_ONLY,
        &state->bulk_handle);
    assert(ret == HG_SUCCESS);

    ret = HG_Bulk_transfer(hgi->context, ExchangerRPC::rpc_bt_callback, state, HG_BULK_PUSH,
                            hgi->addr, state->in.bulk_handle, 0, state->bulk_handle,
                            0, state->out.ret, HG_OP_ID_IGNORE);
    assert(ret == HG_SUCCESS);

    singleton->_debug_write("Bulk Transfer call survived");

    // return HG_SUCCESS;

    /* Main progress will cleanup its structures through the cb's args */
    /* This is due to sharing the same context that was caught by HG_Trigger */

    return hg_return(0);
}

/* callback triggered upon receipt of rpc response */
hg_return_t ExchangerRPC::rpc_callback(const struct hg_cb_info* info) {

    MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
    // close_fd_on_target_rpc_out_t out;
    hg_return_t ret;
    assert(info->ret == HG_SUCCESS);

    ExchangerState* exchanger_state = (ExchangerState*)info->arg;

    /* decode response */
    exchanger_rpc_out_t out;
    ret = HG_Get_output(info->info.forward.handle, &out);
    assert(ret == 0);
    ssize_t r = out.ret;

    /* clean up resources consumed by this rpc */
    //free(input.filename);
    HG_Bulk_free(exchanger_state->bulk_handle);
    HG_Free_output(info->info.forward.handle, &out);
    HG_Destroy(info->info.forward.handle);

    singleton->_debug_write("Got response");

    pthread_cond_signal(&exchanger_state->done_cond);

    // Lucena: This may delete the condition and the mutex before unlocking the thread
    delete exchanger_state;

    return HG_SUCCESS;
}

static hg_return_t rpc_bt_callback(const struct hg_cb_info* info) {

    MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
    singleton->_debug_write("Finished Sending File");
    assert(info->ret == HG_SUCCESS);
    hg_return_t ret;

    ExchangerState *state = (ExchangerState *)info->arg;

    ret = HG_Respond(state->handle, NULL, NULL, &state->out);
    assert(ret == HG_SUCCESS);

    /* clean up resources consumed by this rpc */
    HG_Free_input(state->handle, &state->in);
    HG_Bulk_free(state->bulk_handle);
    HG_Destroy(state->handle);
    free(state->buffer);
    delete state;

    return HG_SUCCESS;
}