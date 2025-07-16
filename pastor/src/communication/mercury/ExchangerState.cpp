#include "ExchangerState.h"

ExchangerState::ExchangerState() {}

ExchangerState::ExchangerState(hg_handle_t handle, state_type state) {
    this->handle = handle;
    hg_return_t ret;
    switch (state) {
        case STATE_INPUT:
            in = (exchanger_rpc_in_t *) malloc(sizeof(exchanger_rpc_in_t));
            break;
        case STATE_OUTPUT:
            ret = HG_Get_input(handle, in);
            out = (exchanger_rpc_out_t *) malloc(sizeof(exchanger_rpc_out_t));
            break;
        case STATE_END:
            ret = HG_Get_output(handle, out);
            break;
    }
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
