#----------------------------------------------------------------
# Generated CMake target import file for configuration "RelWithDebInfo".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "mercury_util" for configuration "RelWithDebInfo"
set_property(TARGET mercury_util APPEND PROPERTY IMPORTED_CONFIGURATIONS RELWITHDEBINFO)
set_target_properties(mercury_util PROPERTIES
  IMPORTED_LOCATION_RELWITHDEBINFO "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmercury_util.so.4.0.0"
  IMPORTED_SONAME_RELWITHDEBINFO "libmercury_util.so.4"
  )

list(APPEND _IMPORT_CHECK_TARGETS mercury_util )
list(APPEND _IMPORT_CHECK_FILES_FOR_mercury_util "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmercury_util.so.4.0.0" )

# Import target "na" for configuration "RelWithDebInfo"
set_property(TARGET na APPEND PROPERTY IMPORTED_CONFIGURATIONS RELWITHDEBINFO)
set_target_properties(na PROPERTIES
  IMPORTED_LINK_DEPENDENT_LIBRARIES_RELWITHDEBINFO "mercury_util"
  IMPORTED_LOCATION_RELWITHDEBINFO "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libna.so.5.0.0"
  IMPORTED_SONAME_RELWITHDEBINFO "libna.so.5"
  )

list(APPEND _IMPORT_CHECK_TARGETS na )
list(APPEND _IMPORT_CHECK_FILES_FOR_na "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libna.so.5.0.0" )

# Import target "mchecksum" for configuration "RelWithDebInfo"
set_property(TARGET mchecksum APPEND PROPERTY IMPORTED_CONFIGURATIONS RELWITHDEBINFO)
set_target_properties(mchecksum PROPERTIES
  IMPORTED_LOCATION_RELWITHDEBINFO "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmchecksum.so.2.0.0"
  IMPORTED_SONAME_RELWITHDEBINFO "libmchecksum.so.2"
  )

list(APPEND _IMPORT_CHECK_TARGETS mchecksum )
list(APPEND _IMPORT_CHECK_FILES_FOR_mchecksum "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmchecksum.so.2.0.0" )

# Import target "mercury" for configuration "RelWithDebInfo"
set_property(TARGET mercury APPEND PROPERTY IMPORTED_CONFIGURATIONS RELWITHDEBINFO)
set_target_properties(mercury PROPERTIES
  IMPORTED_LINK_DEPENDENT_LIBRARIES_RELWITHDEBINFO "mchecksum;mercury_util;na"
  IMPORTED_LOCATION_RELWITHDEBINFO "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmercury.so.2.4.0"
  IMPORTED_SONAME_RELWITHDEBINFO "libmercury.so.2"
  )

list(APPEND _IMPORT_CHECK_TARGETS mercury )
list(APPEND _IMPORT_CHECK_FILES_FOR_mercury "/work2/10444/andre_l_ferreira/frontera/DistMonarch/dependencies/lib/libmercury.so.2.4.0" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
