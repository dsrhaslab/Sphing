cmake_minimum_required(VERSION 3.17.5)
project(thesis VERSION 1.0.0 DESCRIPTION "monarch: ...")

#https://stackoverflow.com/questions/17511496/how-to-create-a-shared-library-with-cmake/45843676#45843676
#https://cgold.readthedocs.io/en/latest/tutorials/libraries/static-shared.html

set(CMAKE_CXX_STANDARD 17)
SET(CMAKE_CXX_STANDARD_REQUIRED ON)
SET(CMAKE_CXX_EXTENSIONS OFF)
SET(CMAKE_CXX_FLAGS -pthread)
list(APPEND CMAKE_PREFIX_PATH $ENV{INSTALL_DIR})

message(STATUS "Install directory: $ENV{INSTALL_DIR}")

# Setup the basic C++ Compiler flags
if (APPLE)
    message(STATUS "Detecting Apple")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -fPIC")
endif (APPLE)

if (UNIX AND NOT APPLE)
    message(STATUS "Detecting UNIX (!Apple)")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -fPIC -Wl,--no-as-needed -ldl -lboost_system -lboost_thread -fpermissive")
endif ()

if (HAVE_CLANG_THREAD_SAFETY)
    target_compile_options(padll PUBLIC -Wthread-safety)
endif (HAVE_CLANG_THREAD_SAFETY)

# Setup the options that CMake can take in
option(MONARCH_INSTALL "Install monarch" OFF)
option(TRANSPARENT_MONARCH "Build monarch transparent version" ON)
option(BUILD_CONTROLLER_EXECUTABLE "Includes the Controller executable on build" OFF)
option(BUILD_LOCAL_TEST "Build Monarch test" OFF) # Monarch test isn't working...
option(INCLUDE_REMOTE "Include remote communication" ON)
option(USE_TCP "Make remote communication use TCP" ON)
option(USE_MERCURY "Make remote communication use MERCURY (VERBS)" OFF)
option(USE_GRPC_SERVER "Build Monarch with GRPC server enabled" OFF)
option(MERCURY_PROTOTYPE "Build Mercury Prototype Test" OFF)

find_package(absl REQUIRED
        PATHS $ENV{INSTALL_DIR})
find_package(Threads REQUIRED)
find_package(mercury REQUIRED
        PATHS $ENV{INSTALL_DIR})

# Include third_party hdr files
include_directories("third_party/utils"
                    "third_party/ctpl"
                    "third_party/tbb/include"
                    "third_party/parallel_hashmap"
                    "$ENV{INSTALL_DIR}/yaml-cpp/include"
                    "$ENV{INSTALL_DIR}/abseil-cpp/build")

set(CMAKE_POSITION_INDEPENDENT_CODE TRUE)

find_library(TBB_LIBRARY
        NAMES libtbb.so.2
        PATHS third_party/tbb/lib)

find_library(YAML_LIBRARY
        NAMES libyaml-cpp.a
        PATHS "$ENV{INSTALL_DIR}/lib")

if (TRANSPARENT_MONARCH)
    message(STATUS "Building transparent Monarch")
    file(GLOB_RECURSE MONARCH_HDR_FILES
            src/data_plane/interfaces/transparent/*.h
            src/data_plane/logic/*.h
            src/helpers/*.h
            src/communication/tcp/*.h
            src/communication/mercury/*.h
            src/communication/messaging.h)

    file(GLOB_RECURSE MONARCH_SRC_FILES
            src/data_plane/interfaces/transparent/*.cpp
            src/data_plane/logic/*.cpp
            src/helpers/*.cpp
            src/communication/tcp/*.cpp
            src/communication/mercury/*.cpp)

else()
    message(STATUS "Building intrusive Monarch")
    file(GLOB_RECURSE MONARCH_HDR_FILES
            src/data_plane/interfaces/intrusive/*.h
            src/data_plane/logic/*.h
            src/helpers/*.h
            src/helpers/murmurhash3/*.h
            )

    file(GLOB_RECURSE MONARCH_SRC_FILES
            src/data_plane/interfaces/intrusive/*.cpp
            src/data_plane/logic/*.cpp
            src/helpers/*.cpp
            src/helpers/murmurhash3/*.cpp
            )

endif()

add_library(monarch
        SHARED
        ${MONARCH_HDR_FILES}
        ${MONARCH_SRC_FILES})

target_link_libraries(monarch
        ${YAML_LIBRARY}
        ${TBB_LIBRARY}
        absl::synchronization
        absl::strings
        absl::container_memory
        absl::hash_function_defaults
        absl::raw_hash_map
        absl::algorithm_container
        absl::memory
        mercury
        )


if(INCLUDE_REMOTE)
    add_compile_definitions(INCLUDE_REMOTE)
    if(USE_GRPC_SERVER)
        add_compile_definitions(INCLUDE_GRPC)
        message(STATUS "Using gRPC via add_subdirectory (FetchContent).")
        include(FetchContent)
        FetchContent_Declare(
            grpc
            GIT_REPOSITORY https://github.com/grpc/grpc.git
            # when using gRPC, you will actually set this to an existing tag, such as
            # v1.25.0, v1.26.0 etc..
            # For the purpose of testing, we override the tag used to the commit
            # that's currently under test.
            GIT_TAG        v1.37.0
            #GIT_TAG        v1.37.0)
            #GIT_TAG         v1.54.0
            CMAKE_ARGS -DgRPC_ABSL_PROVIDER=package -DABSL_DIR=$ENV{INSTALL_DIR}/abseil-cpp/build # TODO: check this to have a general value instead of a specific one for my machine
            )
        FetchContent_MakeAvailable(grpc)

        # Since FetchContent uses add_subdirectory under the hood, we can use
        # the grpc targets directly from this build.
        set(_PROTOBUF_LIBPROTOBUF libprotobuf)
        set(_REFLECTION grpc++_reflection)
        set(_PROTOBUF_PROTOC $<TARGET_FILE:protoc>)
        set(_GRPC_GRPCPP grpc++)
        if(CMAKE_CROSSCOMPILING)
            find_program(_GRPC_CPP_PLUGIN_EXECUTABLE grpc_cpp_plugin)
        else()
            set(_GRPC_CPP_PLUGIN_EXECUTABLE $<TARGET_FILE:grpc_cpp_plugin>)
        endif()

        message(STATUS "Using gRPC ${gRPC_VERSION}")

# ---------------------------------------------------------------------------- #

        # Proto file
        get_filename_component(hw_proto "src/communication/grpc/protos/info_exchange_service.proto" ABSOLUTE)
        get_filename_component(hw_proto "src/communication/grpc/protos/controller_service.proto" ABSOLUTE)
        get_filename_component(hw_proto_path "${hw_proto}" PATH)
        #message(STATUS "hw_proto ${hw_proto}")
        #message(STATUS "hw_proto_path ${hw_proto_path}")
        message(STATUS "DIR: ${CMAKE_CURRENT_BINARY_DIR}")

        # Generated sources
        set(hw_proto_srcs "${CMAKE_CURRENT_BINARY_DIR}/info_exchange_service.pb.cc")
        set(hw_proto_hdrs "${CMAKE_CURRENT_BINARY_DIR}/info_exchange_service.pb.h")
        set(hw_grpc_srcs "${CMAKE_CURRENT_BINARY_DIR}/info_exchange_service.grpc.pb.cc")
        set(hw_grpc_hdrs "${CMAKE_CURRENT_BINARY_DIR}/info_exchange_service.grpc.pb.h")
    
        add_custom_command(
            OUTPUT "${hw_proto_srcs}" "${hw_proto_hdrs}" "${hw_grpc_srcs}" "${hw_grpc_hdrs}"
            COMMAND ${_PROTOBUF_PROTOC}
            ARGS --grpc_out "${CMAKE_CURRENT_BINARY_DIR}"
            --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${hw_proto_path}"
            --plugin=protoc-gen-grpc="${_GRPC_CPP_PLUGIN_EXECUTABLE}"
            "${hw_proto}"
            DEPENDS "${hw_proto}")

        set(hw_proto_srcs "${CMAKE_CURRENT_BINARY_DIR}/controller_service.pb.cc")
        set(hw_proto_hdrs "${CMAKE_CURRENT_BINARY_DIR}/controller_service.pb.h")
        set(hw_grpc_srcs "${CMAKE_CURRENT_BINARY_DIR}/controller_service.grpc.pb.cc")
        set(hw_grpc_hdrs "${CMAKE_CURRENT_BINARY_DIR}/controller_service.grpc.pb.h")

        add_custom_command(
            OUTPUT "${hw_proto_srcs}" "${hw_proto_hdrs}" "${hw_grpc_srcs}" "${hw_grpc_hdrs}"
            COMMAND ${_PROTOBUF_PROTOC}
            ARGS --grpc_out "${CMAKE_CURRENT_BINARY_DIR}"
            --cpp_out "${CMAKE_CURRENT_BINARY_DIR}"
            -I "${hw_proto_path}"
            --plugin=protoc-gen-grpc="${_GRPC_CPP_PLUGIN_EXECUTABLE}"
            "${hw_proto}"
            DEPENDS "${hw_proto}")

        # Include generated *.pb.h files
        include_directories("${CMAKE_CURRENT_BINARY_DIR}")

        # hw_grpc_proto
        add_library(hw_grpc_proto
            ${hw_grpc_srcs}
            ${hw_grpc_hdrs}
            ${hw_proto_srcs}
            ${hw_proto_hdrs})

        target_link_libraries(hw_grpc_proto
            ${_REFLECTION}
            ${_GRPC_GRPCPP}
            ${_PROTOBUF_LIBPROTOBUF})

        target_link_libraries(monarch
            hw_grpc_proto
            ${_REFLECTION}
            ${_GRPC_GRPCPP}
            ${_PROTOBUF_LIBPROTOBUF})
    else()
        if(USE_TCP)
            message("Using TCP")
            add_compile_definitions(INCLUDE_TCP)
        elseif(USE_MERCURY)
            message("Using MERCURY")
            add_compile_definitions(INCLUDE_MERCURY)
            add_compile_definitions(INCLUDE_TCP)
        else()
            message(FATAL_ERROR "Set some communication mechanism to build the application controller")
            EXIT()
        endif(USE_TCP)
    endif(USE_GRPC_SERVER)
endif(INCLUDE_REMOTE)


if (BUILD_CONTROLLER_EXECUTABLE)
    if(NOT INCLUDE_REMOTE)
        message(FATAL_ERROR "Set INCLUDE_REMOTE to build the application controller")
        EXIT()
    endif()
    
    if(USE_GRPC_SERVER)
        file(GLOB_RECURSE CONTROLLER_HDR_FILES src/control_plane/*.h src/helpers/*.h src/communication/grpc/control_plane/*.h)
        file(GLOB_RECURSE CONTROLLER_SRC_FILES src/control_plane/*.cpp src/helpers/*.cpp src/communication/grpc/control_plane/*.cpp)
    else()
        if(USE_TCP)
            file(GLOB_RECURSE CONTROLLER_HDR_FILES src/control_plane/*.h src/helpers/*.h src/communication/tcp/control_plane/*.h)
            file(GLOB_RECURSE CONTROLLER_SRC_FILES src/control_plane/*.cpp src/helpers/*.cpp src/communication/tcp/control_plane/*.cpp)
        else()
            message(FATAL_ERROR "Set some communication mechanism to build the application controller")
        endif(USE_TCP)
    endif(USE_GRPC_SERVER)

    add_executable(controller
            ${CONTROLLER_SRC_FILES}
            ${CONTROLLER_HDR_FILES})

    target_link_libraries(controller
            ${YAML_LIBRARY}
            hw_grpc_proto
            ${_REFLECTION}
            ${_GRPC_GRPCPP}
            ${_PROTOBUF_LIBPROTOBUF}
            absl::synchronization
            absl::strings
            absl::container_memory
            absl::hash_function_defaults
            absl::raw_hash_map
            absl::algorithm_container
            absl::memory
            absl::status
            absl::statusor
            absl::str_format
            absl::time
            absl::base
            absl::numeric
            absl::optional
            absl::variant
            absl::utility
            absl::algorithm
            absl::container
            absl::debugging
            absl::debugging_internal
            absl::hash
            absl::meta
            absl::raw_logging_internal
            absl::strings_internal
            absl::time_zone
            )

endif(BUILD_CONTROLLER_EXECUTABLE)

if(BUILD_LOCAL_TEST)
    add_executable(train
            src/main.cpp
            src/tests/test_class.h
            src/tests/test_class.cpp)

    add_dependencies(train monarch)

    target_link_libraries(train
            ${CMAKE_CURRENT_BINARY_DIR}/libmonarch.so
            ${_GRPC_GRPCPP}
            absl::synchronization
            absl::strings
            absl::container_memory
            absl::hash_function_defaults
            absl::raw_hash_map
            absl::algorithm_container
            absl::memory)

endif(BUILD_LOCAL_TEST)

target_include_directories(monarch
    PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

if(MERCURY_PROTOTYPE)
    add_executable(mercury_prototype
            src/tests/mercury_prototype.cpp)
    add_dependencies(mercury_prototype monarch)
    target_include_directories(mercury_prototype
        PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_link_libraries(mercury_prototype
            ${CMAKE_CURRENT_BINARY_DIR}/libmonarch.so
            ${_GRPC_GRPCPP}
            absl::synchronization
            absl::strings
            absl::container_memory
            absl::hash_function_defaults
            absl::raw_hash_map
            absl::algorithm_container
            absl::memory)
endif(MERCURY_PROTOTYPE)

if(MONARCH_INSTALL)
    #https://cmake.org/cmake/help/git-stage/guide/importing-exporting/index.html
    #https://stackoverflow.com/questions/11096471/how-can-i-install-a-hierarchy-of-files-using-cmake/23766303
    #https://cmake.org/cmake/help/latest/command/target_include_directories.html

    include(GNUInstallDirs)

    install(TARGETS monarch
            EXPORT monarchTargets
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
            INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
    )
    #install(FILES ${MONARCH_HDR_FILES} TYPE INCLUDE)

endif(MONARCH_INSTALL)
