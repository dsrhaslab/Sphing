//
// Created by dantas on 28/02/21.
//
#include <iostream>

#include "../communication/communication.h"
#include "../communication/grpc/control_plane/remote/async_server.h"
#include "control_application.h"
#include "parser/control_configuration_parser.h"

ControlApplication::ControlApplication() { server = new AsyncServer(); }

void ControlApplication::build_metadata_container() {
  std::cout << "Starting metadata container parse" << std::endl;
  service->metadata_container->parse();
  for (auto &str : service->metadata_container->configs())
    std::cout << str;
  server->set_ready();
}

void ControlApplication::run(const std::string &configs_file_path) {
  service = ControlConfigurationParser::parse(configs_file_path);
  std::thread requests_thread(&ControlApplication::build_metadata_container,
                              this);
  requests_thread.detach();
  server->run(service);
}
