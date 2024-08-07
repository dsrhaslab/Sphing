# Mercury and OFI (Libfabric) installation Walkthrough

## Deucalion Installation Script

The Script will try and fill the dependencies folder indicated with Mercury and OFI.

### Run Wrapper

```
#!/bin/sh
if [ -z "$1" ]
    then
        echo "First argument is Dependency Prefix"
    else
        sh Download_Mercury.sh
        sh Install_Mercury_Slurm.sh $1
fi
```

### Get the source code

```
#!/bin/sh
wget https://github.com/ofiwg/libfabric/releases/download/v1.22.0/libfabric-1.22.0.tar.bz2
wget https://github.com/mercury-hpc/mercury/releases/download/v2.3.1/mercury-2.3.1.tar.bz2
```

### Slurm installation

```
#!/bin/sh
export INSTALL_DIR="${1}/dependencies"
sbatch <<EOT
#!/bin/sh
#SBATCH --job-name=install_mercury
#SBATCH --time=48:00:00
#SBATCH --account=i20240002g

module load cmake/3.21.3
module load GCC/10.3.0
module load Boost/1.76.0

mkdir $INSTALL_DIR

bzip2 -dc libfabric-1.22.0.tar.bz2 | tar xvf -
rm libfabric-1.22.0.tar.bz2
cd libfabric-1.22.0
./configure --prefix=$INSTALL_DIR --disable-sockets --disable-opx --disable-psm2 --disable-psm3 --disable-tcp \
    --disable-udp --disable-usnic --disable-shm --disable-efa && make -j 32 && make install
cd ..

bzip2 -dc mercury-2.3.1.tar.bz2 | tar xvf -
rm mercury-2.3.1.tar.bz2
cd mercury-2.3.1
mkdir build 
cd build
cmake .. -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=ON -DBUILD_TESTING_PERF=OFF -DBUILD_TESTING_UNIT=ON \
    -DMERCURY_ENABLE_DEBUG=OFF -DMERCURY_TESTING_ENABLE_PARALLEL=OFF -DMERCURY_USE_BOOST_PP=ON -DMERCURY_USE_CHECKSUMS=ON \
    -DMERCURY_USE_SYSTEM_BOOST=OFF -DMERCURY_USE_SYSTEM_MCHECKSUM=OFF -DMERCURY_USE_XDR=OFF -DNA_USE_DYNAMIC_PLUGINS=OFF \
    -DNA_USE_BMI=OFF -DNA_USE_MPI=OFF -DNA_USE_OFI=ON -DNA_USE_PSM=OFF -DNA_USE_PSM2=OFF -DNA_USE_SM=OFF -DNA_USE_UCX=OFF \
    -DOFI_INCLUDE_DIR=$INSTALL_DIR/include -DOFI_LIBRARY=$INSTALL_DIR/lib/libfabric.so -DCMAKE_INSTALL_PREFIX=$INSTALL_DIR
make && make install
cd ../..
rm -r libfabric-1.22.0
rm -r mercury-2.3.1
EOT
```

## Detailed instructions

### OFI

Get and untar the tarball:

    wget https://github.com/ofiwg/libfabric/releases/download/v1.22.0/libfabric-1.22.0.tar.bz2
    bzip2 -dc libfabric-1.22.0.tar.bz2 | tar xvf -

It's possible that the `verbs`' libraries to use it in user space will not be installed in the node. (In Deucalion they are.)
You can find them on https://github.com/gpudirect/libibverbs (>=v.1.1.8) and https://github.com/ofiwg/librdmacm (>=v.1.0.16).
If you cannot install them on default paths, the library and header files must be set into the environment variables ``CFLAGS``, ``LDFLAGS`` e ``LD_LIBRARY_PATH``.

``libfabric`` is already boostrapped from the tarball, needs to be configured and installed

    cd libfabric-1.22.0
    ./configure --prefix=/path/to/install --enable-verbs=yes && make -j 32 && make install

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

Choose the following options (recommended, press 'c' twice to fully configure press 't' to access the advanced options):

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

