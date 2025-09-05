#include "ExchangerState.h"

#ifndef _debug_write
#define _debug_write(msg) debug_logger->_write(std::string("[ExchangerState] ") + msg)
#endif

ExchangerState::ExchangerState() {}

void ExchangerState::Get_Input() {
    hg_return_t ret;
    ret = HG_Get_input(this->handle, &this->in);
    assert(ret == HG_SUCCESS);
    type = INPUT;
}

void ExchangerState::Get_Output() {
    hg_return_t ret;
    ret = HG_Get_output(this->handle, &this->out);
    assert(ret == HG_SUCCESS);
    type = OUTPUT;
}

ExchangerState::ExchangerState(hg_handle_t handle, Logger *debug_logger) {
    this->handle = handle;
    this->debug_logger = debug_logger;
}

ExchangerState::ExchangerState(hg_bulk_t bulk_handle, Logger *debug_logger) {
    this->bulk_handle = bulk_handle;
    this->debug_logger = debug_logger;
}

ExchangerState::~ExchangerState() {

    if (this->buffer != NULL) free(this->buffer);

    if (this->type == INPUT) {
        _debug_write("Freeing Input");
        HG_Free_input(handle, &this->in);
    } else if (this->type == OUTPUT) {
        _debug_write("Freeing Output");
        HG_Free_output(handle, &this->out);
    }

    if (this->bulk_handle != NULL) {
        _debug_write("Freeing Bulk_Handle");
        HG_Bulk_free(this->bulk_handle);
    }
    
    if (this->handle != NULL) {
        _debug_write("Destroying Handle");
        HG_Destroy(this->handle);
    }
    
}
