#include "mercury_rpc.h"
#include <malloc.h>
#include <assert.h>

/* struct used to carry state of overall operation across callbacks */
struct rpc_state {
    hg_size_t size;
    void *buffer;
    hg_bulk_t bulk_handle;
    hg_handle_t handle;
    file_rpc_in in;
};

hg_id_t rpc_register_updater(hg_class_t *hg_class) {
    return MERCURY_REGISTER(
        hg_class, "my_rpc", rpc_updater_in, rpc_updater_out, rpc_updater_handler);
}

hg_id_t rpc_register_exchanger(hg_class_t *hg_class) {
    return MERCURY_REGISTER(
        hg_class, "my_rpc", rpc_exchanger_in, rpc_exchanger_out, rpc_exchanger_handler);
}

/* callback/handler triggered upon receipt of rpc request */
static hg_return_t
rpc_updater_handler(hg_handle_t handle)
{
    hg_return_t ret;
    struct rpc_state *rpc_state_server;
    const struct hg_info *hgi;

    /* set up state structure */
    rpc_state_server = malloc(sizeof(*rpc_state_server));
    assert(rpc_state_server);
    rpc_state_server->handle = handle;

    /* decode input */
    ret = HG_Get_input(handle, &rpc_state_server->in);
    assert(ret == HG_SUCCESS);

    printf(
        "Got RPC request with file_id: %d\n", rpc_state_server->in.file_id);

    FILE * localfile;
    switch (rpc_state_server->in.file_id)
    {
    case 0:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile", "r");
        break;
    case 1:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile1", "r");
        break;
    case 2:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile2", "r");
        break;
    case 3:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile3", "r");
        break;
    default:
        break;
    }
    assert(localfile);

    fseek(localfile, 0L, SEEK_END);
    rpc_state_server->size = ftell(localfile);
    fseek(localfile, 0L, SEEK_SET);
    rpc_state_server->buffer = calloc(1, rpc_state_server->size * sizeof(char));
    assert(rpc_state_server->buffer);
    
    fread(rpc_state_server->buffer, sizeof(char), rpc_state_server->size, localfile);
    fclose(localfile);

    /* register local target buffer for bulk access */
    hgi = HG_Get_info(handle);
    assert(hgi);
    ret = HG_Bulk_create(hgi->hg_class, 1, &rpc_state_server->buffer,
        &rpc_state_server->size, HG_BULK_READ_ONLY,
        &rpc_state_server->bulk_handle);
    assert(ret == 0);

    /* initiate bulk transfer from server to client */
    ret = HG_Bulk_transfer(hgi->context, bulk_end_cb, rpc_state_server,
        HG_BULK_PUSH, hgi->addr, rpc_state_server->in.bulk_handle, 0,
        rpc_state_server->bulk_handle, 0, rpc_state_server->size, HG_OP_ID_IGNORE);
    assert(ret == 0);
    (void) ret;

    return (0);
}

/* callback/handler triggered upon receipt of rpc request */
static hg_return_t
rpc_exchanger_handler(hg_handle_t handle)
{
    hg_return_t ret;
    struct rpc_state *rpc_state_server;
    const struct hg_info *hgi;

    /* set up state structure */
    rpc_state_server = malloc(sizeof(*rpc_state_server));
    assert(rpc_state_server);
    rpc_state_server->handle = handle;

    /* decode input */
    ret = HG_Get_input(handle, &rpc_state_server->in);
    assert(ret == HG_SUCCESS);

    printf(
        "Got RPC request with file_id: %d\n", rpc_state_server->in.file_id);

    FILE * localfile;
    switch (rpc_state_server->in.file_id)
    {
    case 0:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile", "r");
        break;
    case 1:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile1", "r");
        break;
    case 2:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile2", "r");
        break;
    case 3:
        localfile = fopen("/mnt/d/Trabalho/Universidade/Haslab/Mercury/mercury-2.3.1/files/localfile3", "r");
        break;
    default:
        break;
    }
    assert(localfile);

    fseek(localfile, 0L, SEEK_END);
    rpc_state_server->size = ftell(localfile);
    fseek(localfile, 0L, SEEK_SET);
    rpc_state_server->buffer = calloc(1, rpc_state_server->size * sizeof(char));
    assert(rpc_state_server->buffer);
    
    fread(rpc_state_server->buffer, sizeof(char), rpc_state_server->size, localfile);
    fclose(localfile);

    /* register local target buffer for bulk access */
    hgi = HG_Get_info(handle);
    assert(hgi);
    ret = HG_Bulk_create(hgi->hg_class, 1, &rpc_state_server->buffer,
        &rpc_state_server->size, HG_BULK_READ_ONLY,
        &rpc_state_server->bulk_handle);
    assert(ret == 0);

    /* initiate bulk transfer from server to client */
    ret = HG_Bulk_transfer(hgi->context, bulk_end_cb, rpc_state_server,
        HG_BULK_PUSH, hgi->addr, rpc_state_server->in.bulk_handle, 0,
        rpc_state_server->bulk_handle, 0, rpc_state_server->size, HG_OP_ID_IGNORE);
    assert(ret == 0);
    (void) ret;

    return (0);
}