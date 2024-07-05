#include "mercury_engine.h"
#include <assert.h>
#include <string>
#include <vector>

void rpc_listener_init(hg_bool_t listen, std::string local_addr, rpc_register rpc_register_function) {
    int ret;
    hg_id_t tmp;
    hg_class_t *hg_class;
    hg_context_t *hg_context;

    HG_Set_log_level("warning");

    /* boilerplate HG initialization steps */
    hg_class = HG_Init(local_addr.c_str(), listen);
    assert(hg_class);

    hg_context = HG_Context_create(hg_class);
    assert(hg_context);

    /* boilerplate register rpc type with Mercury */
    tmp = rpc_register_function(hg_class);

    /* drive progress */
    hg_progress_fn(hg_context);

    return;
}

static void *hg_progress_fn(hg_context_t *hg_context) {
    hg_return_t ret;
    unsigned int actual_count;

    while (!hg_progress_shutdown_flag) {
        do {
            ret = HG_Trigger(hg_context, 0, 1, &actual_count);
        } while (
            (ret == HG_SUCCESS) && actual_count && !hg_progress_shutdown_flag);

        if (!hg_progress_shutdown_flag)
            HG_Progress(hg_context, 100);
    }

    return (NULL);
}