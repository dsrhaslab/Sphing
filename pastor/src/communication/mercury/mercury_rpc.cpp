#include "mercury_rpc.h"
#include "mercury_messaging.h"
#include <assert.h>
#include <iostream>
#include <malloc.h>
#include <netdb.h>
#include <sys/socket.h>
#include <thread>

/* callback/handler triggered upon receipt of rpc request */
hg_return_t rpc_updater_handler(hg_handle_t handle) {
  // mutex do singleton
  MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
  hg_return_t ret;
  rpc_updater_in input;

  /* decode input */
  ret = HG_Get_input(handle, &input);
  assert(ret == HG_SUCCESS);

  std::string file(input.filename);
  std::string worker(input.worker);

  printf("[Mercury, %s]: Triggered Updater Handler. filename: %s; worker: %s\n",
         singleton->self_ip.c_str(), file.c_str(),
         worker.c_str());
  fflush(stdout);
  singleton->policy->update(worker, file);

  return HG_SUCCESS;
}

/* callback/handler triggered upon receipt of rpc request */
static hg_return_t rpc_exchanger_handler(hg_handle_t handle) {
  MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
  printf("[Mercury, %s]: Triggered Exchanger Handler\n",
         MercuryMessaging::singleton->self_ip.c_str());
  fflush(stdout);
  singleton->sender(handle);

  return HG_SUCCESS;
}

static hg_return_t cb_bulk_end_sender(const struct hg_cb_info *info) {
  printf("[Mercury]: Finished Sending File\n");
  fflush(stdout);
  assert(info->ret == HG_SUCCESS);
  hg_return_t ret;
  // printf("Callback called at the end of bulk transfer.");

  sender_state *state = (sender_state *)info->arg;

  ret = HG_Respond(state->handle, NULL, NULL, &state->out);
  assert(ret == HG_SUCCESS);

  /* clean up resources consumed by this rpc */
  HG_Bulk_free(state->bulk_handle);
  HG_Destroy(state->handle);
  free(state->buffer);
  free(state);

  return HG_SUCCESS;
}

hg_id_t rpc_register_updater(hg_class_t *hg_class) {
  return MERCURY_REGISTER(hg_class, "rpc_updater", rpc_updater_in, void,
                          rpc_updater_handler);
}

hg_id_t rpc_register_exchanger(hg_class_t *hg_class) {
  return MERCURY_REGISTER(hg_class, "rpc_exchanger", rpc_exchanger_in, void,
                          rpc_exchanger_handler);
}