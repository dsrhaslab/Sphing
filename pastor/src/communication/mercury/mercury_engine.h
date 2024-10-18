#include <mercury.h>
#include <mercury_macros.h>
#include <string>

typedef hg_id_t rpc_register(hg_class_t *hg_class);
void rpc_listener_init(hg_id_t *id_pointer, hg_class_t **class_pointer,
                       hg_context_t **context_pointer, hg_bool_t listen,
                       std::string local_addr,
                       rpc_register rpc_register_function,
                       hg_bool_t disable_response);
void *hg_progress_function(hg_context_t *hg_context);
void hg_engine_create_handle(hg_context_t *hg_context, hg_addr_t addr,
                             hg_id_t id, hg_handle_t *handle);
void hg_engine_addr_lookup(hg_class_t *hg_class, const char *name,
                           hg_addr_t *addr);
void hg_engine_addr_free(hg_class_t *hg_class, hg_addr_t addr);
void hg_engine_print_self_addr(hg_class_t *hg_class);