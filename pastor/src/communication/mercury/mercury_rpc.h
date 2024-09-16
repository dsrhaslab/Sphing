#include <mercury.h>
#include <mercury_macros.h>
#include <mercury_types.h>
#include <mercury_proc_string.h>

MERCURY_GEN_PROC(rpc_updater_in, 
                ((hg_const_string_t) (filename))
                ((hg_const_string_t) (worker)))
//MERCURY_GEN_PROC(rpc_updater_out)

MERCURY_GEN_PROC(rpc_exchanger_in, 
                ((hg_const_string_t) (filename))
                ((uint32_t) (offset))
                ((uint64_t) (requested_size))
                ((hg_bulk_t) (bulk_handle)))
MERCURY_GEN_PROC(rpc_exchanger_out, ((uint64_t) (ret)))

hg_id_t rpc_register_updater(hg_class_t *hg_class);
hg_id_t rpc_register_exchanger(hg_class_t *hg_class);
static hg_return_t cb_bulk_end_sender(const struct hg_cb_info *info);

/* struct used to carry state of overall operation across callbacks */
typedef struct sender_state {
    void *buffer;
    hg_bulk_t bulk_handle;
    hg_handle_t handle;
    rpc_exchanger_out out;
} sender_state;