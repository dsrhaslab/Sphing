#----------------------------------------------------------------
# Generated CMake target import file for configuration "RelWithDebInfo".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "mchecksum" for configuration "RelWithDebInfo"
set_property(TARGET mchecksum APPEND PROPERTY IMPORTED_CONFIGURATIONS RELWITHDEBINFO)
set_target_properties(mchecksum PROPERTIES
  IMPORTED_LOCATION_RELWITHDEBINFO "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmchecksum.so.2.0.0"
  IMPORTED_SONAME_RELWITHDEBINFO "libmchecksum.so.2"
  )

list(APPEND _IMPORT_CHECK_TARGETS mchecksum )
list(APPEND _IMPORT_CHECK_FILES_FOR_mchecksum "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmchecksum.so.2.0.0" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
