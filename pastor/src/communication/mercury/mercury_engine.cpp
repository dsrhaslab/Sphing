#include <mercury.h>
#include <mercury_macros.h>
#include "mercury_engine.h"
#include "mercury_messaging.h"
#include <assert.h>
#include <string>
#include <vector>

void rpc_listener_init(hg_id_t *id_pointer, 
                          hg_class_t **class_pointer,
                          hg_context_t **context_pointer,
                          hg_bool_t listen, 
                          std::string local_addr, 
                          rpc_register rpc_register_function, 
                          hg_bool_t disable_response) {
    printf("[Mercury]: Debug 1\n");
    fflush(stdout);
    int ret;
    hg_class_t *hg_class;
    hg_context_t *hg_context;

    HG_Set_log_level("debug");
    printf("[Mercury]: Debug 2 %s\n", local_addr.c_str());
    fflush(stdout);
    /* boilerplate HG initialization steps */
    hg_class = HG_Init(local_addr.c_str(), listen);
    assert(hg_class);
    (*class_pointer) = hg_class;

    printf("[Mercury]: Debug 3\n");
    fflush(stdout);
    hg_engine_print_self_addr(hg_class);

    printf("[Mercury]: Debug 4\n");
    fflush(stdout);
    hg_context = HG_Context_create(hg_class);
    assert(hg_context);
    (*context_pointer) = hg_context;

    printf("[Mercury]: Debug 5\n");
    fflush(stdout);
    /* boilerplate register rpc type with Mercury */
    (*id_pointer) = rpc_register_function(hg_class);

    if (disable_response == HG_TRUE) {
        HG_Registered_disable_response(hg_class, *id_pointer, disable_response);
    }

    /* drive progress */

    printf("[Mercury]: Driving Progress for Handler\n");
    fflush(stdout);
    hg_progress_function(hg_context);
}

void
hg_engine_print_self_addr(hg_class_t *hg_class)
{
    hg_return_t ret;
    hg_addr_t addr;
    char buf[64] = {'\0'};
    hg_size_t buf_size = 64;

    ret = HG_Addr_self(hg_class, &addr);
    assert(ret == HG_SUCCESS);
    (void) ret;

    ret = HG_Addr_to_string(hg_class, buf, &buf_size, addr);
    assert(ret == HG_SUCCESS);
    (void) ret;

    printf("[Mercury]: Address String: \"%s\"\n", buf);
    fflush(stdout);

    ret = HG_Addr_free(hg_class, addr);
    assert(ret == HG_SUCCESS);
    (void) ret;

    return;
}

void
hg_engine_create_handle(hg_context_t *hg_context, hg_addr_t addr, 
                        hg_id_t id, hg_handle_t *handle)
{
    hg_return_t ret;

    ret = HG_Create(hg_context, addr, id, handle);
    assert(ret == HG_SUCCESS);
    (void) ret;

    return;
}

void
hg_engine_addr_lookup(hg_class_t *hg_class, const char *name, hg_addr_t *addr)
{
    hg_return_t ret;

    ret = HG_Addr_lookup2(hg_class, name, addr);
    assert(ret == HG_SUCCESS);
    (void) ret;

    return;
}

void
hg_engine_addr_free(hg_class_t *hg_class, hg_addr_t addr)
{
    hg_return_t ret;

    ret = HG_Addr_free(hg_class, addr);
    assert(ret == HG_SUCCESS);
    (void) ret;

    return;
}

void *hg_progress_function(hg_context_t *hg_context) {
    hg_return_t ret;
    unsigned int actual_count;

    while (1) {
        do {
            ret = HG_Trigger(hg_context, 0, 1, &actual_count);
        } while (
            (ret == HG_SUCCESS) && actual_count);

        HG_Progress(hg_context, 100);
    }

    std:printf("[Mercury]: Progress Broke\n");
    fflush(stdout);
    return (NULL);
}