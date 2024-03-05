class ConfigurationParser {
private:
#if defined(INCLUDE_REMOTE)
  static HierarchicalDataPlaneBuilder *
  parseHierarchicalDataPlaneBuilder(RemoteStageBuilder *rbuilder,
                                    YAML::Node root_data_plane_configs);
#endif
public:
#if defined(INCLUDE_REMOTE)
  static DataPlane *parse(RemoteStageBuilder *rbuilder);
#endif
};