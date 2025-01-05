#-----------------------------------------------------------------------------
# mchecksum-config.cmake - MChecksum CMake configuration file for external projects.
#-----------------------------------------------------------------------------
set(__mchecksum_install_tree TRUE)
if(__mchecksum_install_tree)
  get_filename_component(location "${CMAKE_CURRENT_LIST_FILE}" PATH)
  set(MCHECKSUM_CONFIG_TARGETS_FILE "${location}/mchecksum-targets.cmake")
else()
  # This is the build location.
  set(MCHECKSUM_CONFIG_TARGETS_FILE "/scratch1/10444/andre_l_ferreira/mercury-2.4.0/build/src/mchecksum/src/mchecksum-targets.cmake")
endif()

#-----------------------------------------------------------------------------
# Version information for MChecksum
#-----------------------------------------------------------------------------
set(MCHECKSUM_VERSION_MAJOR   2)
set(MCHECKSUM_VERSION_MINOR   0)
set(MCHECKSUM_VERSION_PATCH   0)
set(MCHECKSUM_VERSION_FULL    2.0.0)
set(MCHECKSUM_VERSION         2.0)

#-----------------------------------------------------------------------------
# Don't include targets if this file is being picked up by another
# project which has already built MChecksum as a subproject
#-----------------------------------------------------------------------------
if(NOT TARGET "mchecksum" AND NOT MCHECKSUM_INSTALL_SKIP_TARGETS)
  include(${MCHECKSUM_CONFIG_TARGETS_FILE})
endif()

# cleanup
unset(__mchecksum_install_tree)
