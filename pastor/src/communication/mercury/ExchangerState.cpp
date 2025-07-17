#include "ExchangerState.h"

ExchangerState::ExchangerState() {}

ExchangerState::ExchangerState(hg_handle_t handle) {
    this->handle = handle;
}

void ExchangerState::Get_Input() {
    hg_return_t ret;
    ret = HG_Get_input(this->handle, this->in);
    assert(ret == HG_SUCCESS);
    input_state = INPUT;
}

void ExchangerState::Get_Output() {
    hg_return_t ret;
    ret = HG_Get_output(this->handle, this->out);
    assert(ret == HG_SUCCESS);
    input_state = OUTPUT;
}

ExchangerState::ExchangerState(hg_bulk_t bulk_handle) {
    this->bulk_handle = bulk_handle;
}

ExchangerState::~ExchangerState() {

    if (this->buffer != NULL) free(this->buffer);

    if (this->input_state == INPUT) {
        HG_Free_input(handle, &this->in);
    } else if (this->input_state == OUTPUT) {
        HG_Free_output(handle, &this->out);
    }

    if (this->handle != NULL) HG_Destroy(this->handle);

    if (this->bulk_handle != NULL) HG_Bulk_free(this->bulk_handle);
    
}
