#include <mercury.h>
#include <mercury_macros.h>

MERCURY_GEN_PROC(rpc_updater_out)
MERCURY_GEN_PROC(rpc_updater_in)

MERCURY_GEN_PROC(rpc_exchanger_out)
MERCURY_GEN_PROC(rpc_exchanger_in)

static pthread_t hg_progress_tid;
static int hg_progress_shutdown_flag = 0;

typedef hg_id_t rpc_register(hg_class_t *hg_class);

hg_id_t rpc_register_updater(hg_class_t *hg_class);
hg_id_t rpc_register_exchanger(hg_class_t *hg_class);

static void *hg_progress_fn(hg_context_t *hg_context);
void rpc_listener_init(hg_bool_t listen, std::string local_addr, rpc_register rpc_register_function);
