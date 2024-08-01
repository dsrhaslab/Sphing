Mercury and OFI (Libfabric) installation Walkthrough

### OFI

Get and untar the tarball:

    wget https://github.com/ofiwg/libfabric/releases/download/v1.22.0/libfabric-1.22.0.tar.bz2
    bzip2 -dc libfabric-1.22.0.tar.bz2 | tar xvf -

``libfabric`` is already boostrapped from the tarball, needs to be configured and installed

    cd libfabric-1.22.0
    ./configure --prefix=/path/to/install --enable-verbs=yes && make -j 32 && make install

It's possible that the `verbs`' libraries to use it in user space will not be installed in the node.
You can find them on https://github.com/gpudirect/libibverbs (>=v.1.1.8) and https://github.com/ofiwg/librdmacm (>=v.1.0.16).
If you cannot install them on default paths, the library and header files must be set into the environment variables ``CFLAGS``, ``LDFLAGS`` e ``LD_LIBRARY_PATH``.

### Mercury

Get and untar the tarball:

    wget https://github.com/mercury-hpc/mercury/releases/download/v2.3.1/mercury-2.3.1.tar.bz2
    bzip2 -dc mercury-2.3.1.tar.bz2 | tar xvf -

Create an out-of-source build:

    cd mercury-2.3.1
    mkdir build
    cd build

The installation is done through CMake.

    ccmake ..

Choose the following options (recommended, press 't' to access the advanced options):

    BUILD_SHARED_LIBS                ON (or OFF if the library you link
                                     against requires static libraries)
    BUILD_TESTING                    OFF
    BUILD_TESTING_PERF               OFF
    BUILD_TESTING_UNIT               OFF
    Boost_INCLUDE_DIR                /path/to/boost/include/directory
    CMAKE_INSTALL_PREFIX             /path/to/install/directory
    MERCURY_ENABLE_DEBUG             OFF
    MERCURY_TESTING_ENABLE_PARALLEL  OFF
    MERCURY_USE_BOOST_PP             ON
    MERCURY_USE_CHECKSUMS            ON
    MERCURY_USE_SYSTEM_BOOST         OFF
    MERCURY_USE_SYSTEM_MCHECKSUM     OFF
    MERCURY_USE_XDR                  OFF
    NA_USE_DYNAMIC_PLUGINS           OFF
    NA_USE_BMI                       OFF
    NA_USE_MPI                       OFF
    NA_USE_OFI                       ON
    NA_USE_PSM                       OFF
    NA_USE_PSM2                      OFF
    NA_USE_SM                        OFF
    NA_USE_UCX                       OFF
    OFI_INCLUDE_DIR                  /path/to/libfabric/include/directory
    OFI_LIBRARY                      /path/to/libfabric/install/directory/lib/libfabric.so

Configure with 'c', so you can generate the Makefiles with 'g' and then compile/install Mercury

    make && make install

