#include "ExchangerState.h"

ExchangerState::ExchangerState() {}

ExchangerState::ExchangerState(hg_handle_t handle) {
    this->handle = handle;
}

ExchangerState::ExchangerState(hg_bulk_t bulk_handle) {
    this->bulk_handle = bulk_handle;
}

ExchangerState::~ExchangerState() {
    
    if (this->buffer != NULL) free(this->buffer);

    if (this->in != NULL) HG_Free_input(handle, in);
    if (this->out != NULL) HG_Free_output(handle, out);;

    if (this->handle != NULL) HG_Destroy(this->handle);

    if (this->bulk_handle != NULL) HG_Bulk_free(this->bulk_handle);
    
}
