#include "mercury_messaging.h"
#include "mercury_engine.h"
#include "mercury_rpc.h"
#include <arpa/inet.h>
#include <assert.h>
#include <iostream>
#include <mutex>
#include <netdb.h>

#define UPDATER_PORT 50051
#define EXCHANGER_PORT 50052

MercuryMessaging *MercuryMessaging::singleton = nullptr;
//std::mutex MercuryMessaging::singleton_mutex_;

void MercuryMessaging::updater(Policy *policy) {

  /* drive progress */
  printf("[Mercury]: Driving Progress for Updater Handler %d\n",
         MercuryMessaging::singleton);
  fflush(stdout);
  hg_progress_function(MercuryMessaging::singleton->rpc_updater_context);

  /* possibly start a wait for a shutdown notice, would require retrieving the
   * register boilerplate out */
}

void MercuryMessaging::exchanger(std::vector<std::string> workers_ip,
                                 std::string self_ip, Policy *policy) {

  /* drive progress */
  printf("[Mercury]: Driving Progress for Exchanger Handler %d\n",
         MercuryMessaging::singleton);
  fflush(stdout);
  hg_progress_function(MercuryMessaging::singleton->rpc_exchanger_context);

  /* possibly start a wait for a shutdown notice, would require retrieving the
   * register boilerplate out */
}

void MercuryMessaging::sender(hg_handle_t handle) {

  /* create bulk_state for callbacks (needed to free after transfer) */
  MercuryMessaging *singleton = MercuryMessaging::Get_Instance();
  sender_state *state = (sender_state *)malloc(sizeof(sender_state *));
  assert(state);
  state->handle = handle;

  hg_return_t ret;
  int offset, size;

  /* decode input */
  ret = HG_Get_input(handle, &state->in);
  assert(ret == HG_SUCCESS);

  printf("[Mercury, %s]: Test of filename: %s\n", self_ip.c_str(), state->in.filename);

  std::string file(state->in.filename);
  offset = state->in.offset;
  size = state->in.requested_size;

  std::string debug_message = "[Mercury, " + singleton->self_ip + "]: Sender — file " + file +
                              " at offset " + std::to_string(offset) + " of size " + std::to_string(size);
  std::cout << debug_message << std::endl;

  state->buffer = calloc(1, size * sizeof(char));
  state->out.ret = singleton->policy->get_file(
      file, offset, size, (char *)state->buffer);

  if (size < state->out.ret) {
    state->out.ret = 0;
  } else {
    state->out.ret = state->in.requested_size;
  }

  /* register local target buffer for bulk access */
  const struct hg_info *hgi;
  hgi = HG_Get_info(handle);
  assert(hgi);

  /* register buffer for rdma/bulk access by server */
  ret = HG_Bulk_create(hgi->hg_class, 1, &state->buffer, &state->out.ret, HG_BULK_READ_ONLY,
                       &state->bulk_handle);
  assert(ret == HG_SUCCESS);

  ret = HG_Bulk_transfer(hgi->context, cb_bulk_end_sender, state, HG_BULK_PUSH,
                         hgi->addr, state->in.bulk_handle, 0, state->bulk_handle,
                         0, state->out.ret, HG_OP_ID_IGNORE);

  assert(ret == HG_SUCCESS);

  std::cout << "[Mercury] Bulk Transfer call survived" << std::endl;

  // return HG_SUCCESS;

  /* Main progress will cleanup its structures through the cb's args */
  /* This is due to sharing the same context that was caught by HG_Trigger */
}

ssize_t MercuryMessaging::send_exchange_request(std::string worker,
                                                FileInfo *fi, char *result,
                                                uint64_t offset,
                                                size_t requested_size,
                                                Logger *debug_logger) {
  hg_addr_t worker_addr;
  std::string addr = std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE +
                     worker + ":" + std::to_string(EXCHANGER_PORT);
  hg_engine_addr_lookup(rpc_exchanger_class, addr.c_str(), &worker_addr);

  rpc_exchanger_in input;
  input.filename = (char *) malloc(sizeof(char)*(fi->get_name().length()+1));
  snprintf(input.filename, fi->get_name().length()+1, "%s", fi->get_name().c_str());
  input.offset = offset;
  input.requested_size = requested_size;

  /* create new context for this specific request */
  hg_context_t *context;
  context = HG_Context_create(rpc_exchanger_class);
  assert(context);

  /* create handle to represent this rpc operation */
  hg_handle_t handle;
  hg_engine_create_handle(context, worker_addr, rpc_exchanger_id, &handle);

  /* register buffer for rdma/bulk access by server */
  hg_return_t ret;
  hg_bulk_t bulk_handle;
  ret = HG_Bulk_create(rpc_exchanger_class, 1, (void **)&result,
                       &input.requested_size, HG_BULK_WRITE_ONLY,
                       &input.bulk_handle);
  bulk_handle = input.bulk_handle;
  assert(ret == HG_SUCCESS);

  printf("[Mercury, %s] Send_Exchange_Request - Sent Bulk Transfer for file %s at offset %d of size %d to worker %s\n",
    self_ip.c_str(), input.filename, input.offset, input.requested_size, worker.c_str());
  fflush(stdout);

  ret = HG_Forward(handle, NULL, NULL, &input);
  assert(ret == HG_SUCCESS);

  hg_engine_addr_free(rpc_exchanger_class, worker_addr);

  /* Need to block until the response is dealt with */
  /* Still need to clean sender_state through cb_send_exchange_request */
  unsigned int actual_count;
  ret = HG_RETURN_MAX;

  //std::string debug_message = "[Mercury, " + self_ip +
  //                "]: Send_Exchange_Request - Sent Bulk Transfer for file " + fi->get_name() +
  //                " at offset " + std::to_string(offset) + " of size " + std::to_string(requested_size) +
  //                " to worker " + worker;
  //std::cout << debug_message << std::endl;
  while (ret != HG_SUCCESS) {

    /* Keep calling Progress even in the case of timeout */
    while (HG_Progress(context, 100) != HG_SUCCESS)
      ;

    ret = HG_Trigger(context, 0, 1, &actual_count);
  }
  printf("[Mercury, %s] Send_Exchange_Request - FINISHED Bulk Transfer for file %s at offset %d of size %d to worker %s\n",
    self_ip.c_str(), input.filename, input.offset, input.requested_size, worker.c_str());
  fflush(stdout);

  /* decode response */
  rpc_exchanger_out out;
  ret = HG_Get_output(handle, &out);
  assert(ret == 0);
  ssize_t r = out.ret;

  /* clean up resources consumed by this rpc */
  free(input.filename);
  HG_Bulk_free(bulk_handle);
  HG_Free_output(handle, &out);
  HG_Destroy(handle);
  HG_Context_destroy(context);

  return r;
}

void MercuryMessaging::inform_placement_to_workers(
    std::vector<std::string> workers_ip, std::string self_ip, FileInfo *fi) {
  std::string debug_message = "[Mercury, " + self_ip + 
                              "]: Inform_Placement_To_Workers: Start, filename: " + fi->get_name();
  std::cout << debug_message << std::endl;
  hg_addr_t worker_addr;
  for (std::string worker : workers_ip) {
    std::string addr = std::string(TRANSFER_PROTOCOL) + "://" +
                       TRANSFER_DEVICE + worker + ":" +
                       std::to_string(UPDATER_PORT);
    hg_engine_addr_lookup(rpc_updater_class, addr.c_str(), &worker_addr);

    /* create handle to represent this rpc operation */
    hg_handle_t handle;
    hg_engine_create_handle(rpc_updater_context, worker_addr, rpc_updater_id,
                            &handle);

    rpc_updater_in input;
    input.filename = (char *) malloc(sizeof(char)*(fi->get_name().length()+1));
    snprintf(input.filename, fi->get_name().length()+1, "%s", fi->get_name().c_str());
    input.worker = self_ip.c_str();

    printf("[Mercury, %s]: Informing %s of file %s\n", self_ip.c_str(),
           worker.c_str(), input.filename);
    fflush(stdout);
    hg_return_t ret;
    ret = HG_Forward(handle, NULL, NULL, &input);
    assert(ret == 0);

    /* clean up resources consumed by this rpc */
    HG_Destroy(handle);

    hg_engine_addr_free(rpc_updater_class, worker_addr);
  }
}

void MercuryMessaging::debug_write(const std::string &msg) {
  debug_logger->_write("[MercuryMessaging] " + msg);
}

MercuryMessaging *MercuryMessaging::Get_Instance(std::string self_ip, 
                                                std::vector<std::string> workers_ip,
                                                Policy *policy) {
  //std::lock_guard<std::mutex> lock(singleton_mutex_);
  if (singleton == nullptr) {
    printf("[Mercury]: MercuryMessaging::singleton Setup: %d\n",
      MercuryMessaging::singleton);
    singleton = new MercuryMessaging(self_ip, workers_ip, policy);
  }
  return singleton;
}

MercuryMessaging *MercuryMessaging::Get_Instance() {
  //std::lock_guard<std::mutex> lock(singleton_mutex_);
  assert(singleton != nullptr);
  return singleton;
}

MercuryMessaging::MercuryMessaging(std::string self_ip_,
                                   std::vector<std::string> workers_ip_,
                                   Policy *policy_) {
  // mutex no MercuryMessaging::singleton
  this->self_ip = self_ip_;
  this->workers_ip = workers_ip_;
  this->policy = policy_;
  fflush(stdout);

  // Begin Updater Listener
  if (policy->receives_updates() &&
      this->rpc_updater_class == NULL) {
    printf("[Mercury]: Listener Init - Updater\n");
    fflush(stdout);
    rpc_listener_init(&(this->rpc_updater_id),
                      &(this->rpc_updater_class),
                      &(this->rpc_updater_context),
                      HG_TRUE,
                      std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE + self_ip + ":" + std::to_string(UPDATER_PORT),
                      rpc_register_updater, HG_TRUE);
  }

  // Begin Exchanger Listener
  if (this->rpc_exchanger_class == NULL) {
    printf("[Mercury]: Listener Init - Exchanger\n");
    fflush(stdout);
    rpc_listener_init(&(this->rpc_exchanger_id),
                      &(this->rpc_exchanger_class),
                      &(this->rpc_exchanger_context),
                      HG_TRUE,
                      std::string(TRANSFER_PROTOCOL) + "://" + TRANSFER_DEVICE + self_ip + ":" + std::to_string(EXCHANGER_PORT),
                      rpc_register_exchanger, HG_FALSE);
  }
}