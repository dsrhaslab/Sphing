#if defined(INCLUDE_REMOTE)
#include "../remote/remote_stage_builder.h"
#endif

#if defined(INCLUDE_REMOTE)
HierarchicalDataPlaneBuilder *
ConfigurationParser::parseHierarchicalDataPlaneBuilder(
    RemoteStageBuilder *rbuilder, YAML::Node root_configs) {
  YAML::Node configs = root_configs["data_plane"];
  YAML::Node hierarchy = configs["hierarchy"];
  HierarchicalDataPlaneBuilder *builder = HierarchicalDataPlane::create(
      rbuilder->get_instance_identifier(), rbuilder->get_world_size(),
      rbuilder->get_number_of_workers(), hierarchy.size());

  if (configs["storage_sync_timeout"]) {
    builder->with_storage_synchronization_timeout(
        configs["storage_sync_timeout"].as<int>());
  }

  parse_storage_matrix(builder, root_configs, rbuilder->get_world_size(),
                       rbuilder->get_number_of_workers());
  parse_thread_pool(builder, root_configs);
  parse_rate_limiter(builder, root_configs);

  if (root_configs["debug"].as<std::string>() == "true")
    builder->with_debug_enabled(root_configs["home_dir"].as<std::string>() +
                                    DEBUG_DIR,
                                rbuilder->get_instance_identifier());

  auto type = configs["type"].as<std::string>();
  auto has_shareable_file_descriptors = false;
  if (configs["has_shareable_file_descriptors"] &&
      configs["has_shareable_file_descriptors"].as<std::string>() == "true") {
    has_shareable_file_descriptors = true;
  }
  builder->with_metadata_container(
      rbuilder->get_metadata_container(type, has_shareable_file_descriptors));
  builder->with_type(type);
  builder->with_profiling_enabled(parseProfiler(root_configs));
  return builder;
}
#endif

#if defined(INCLUDE_REMOTE)
DataPlane *ConfigurationParser::parse(RemoteStageBuilder *rbuilder) {
  std::string dp_configuration = rbuilder->get_configuration();
  std::istringstream ss(dp_configuration);
  YAML::Node configs = YAML::Load(dp_configuration);
  parse_home_dir(configs);
  auto *hierarchical_data_plane_builder =
      parseHierarchicalDataPlaneBuilder(rbuilder, configs);
  auto *data_plane = parseDataPlane(hierarchical_data_plane_builder, configs);
  return data_plane;
}
#endif