#include "ExchangerState.h"

ExchangerState::ExchangerState() {}

ExchangerState::ExchangerState(hg_handle_t handle) {
    this->handle = handle;
    in = (exchanger_rpc_in_t *) malloc(sizeof(exchanger_rpc_in_t));
    out = (exchanger_rpc_out_t *) malloc(sizeof(exchanger_rpc_out_t));
}

void ExchangerState::Get_Input() {
    hg_return_t ret;
    ret = HG_Get_input(this->handle, this->in);
    assert(ret == HG_SUCCESS);
}

void ExchangerState::Get_Output() {
    hg_return_t ret;
    ret = HG_Get_output(this->handle, this->out);
    assert(ret == HG_SUCCESS);
}

ExchangerState::ExchangerState(hg_bulk_t bulk_handle) {
    this->bulk_handle = bulk_handle;
}

ExchangerState::~ExchangerState() {
    
    if (this->buffer != NULL) free(this->buffer);

    if (this->in != NULL) HG_Free_input(handle, in);
    if (this->out != NULL) HG_Free_output(handle, out);

    if (this->handle != NULL) HG_Destroy(this->handle);

    if (this->bulk_handle != NULL) HG_Bulk_free(this->bulk_handle);
    
}
