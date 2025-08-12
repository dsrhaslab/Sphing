#!/bin/sh
if [ -z "$TASK_ID" -o -z "$WRKS_ADDRS" -o -z "$REPLICATOR" ] ; then
        echo "Don't forget to export TASK_ID and WRKS_ADDRS and REPLICATOR"
else

    export SCRIPT_DIR=$( cd -- "$( dirname -- "${BASH_SOURCE[0]:-$0}" )" &> /dev/null && pwd )
        rm -rf /projects/I20240002/andrelucena/middleware_output/debugger
        rm -rf /tmp/oimages_tfrecords

        if [ ! -z $1 ] ; then
                export TASK_ID=$1
        fi
        #PROFILE_PATH=/etc/profile
        HOME_DIR=/projects/I20240002/andrelucena
        SCRATCH=$HOME_DIR

        POLICY="tests" # "distmonarch" "hvac" "naive"

        SCRATCH="/projects/I20240002/andrelucena"
        CONFIGS_FOLDER=$SCRATCH/DistMonarch/configurations/deucalion/$POLICY

        # OPTIMIZER=$5 -> a beatriz falou disto, mas nos scripts dela nunca usa...

        CONFIG_FILE=tf_placement_100g_disk_imagenet_debug.yaml # "tf_placement_100g_disk.yaml" "tf_placement_100g_disk_imagenet.yaml"

        export INSTALL_DIR=$SCRATCH/DistMonarch/dependencies
        export MONARCH_DIR=$SCRATCH/DistMonarch/pastor/build_tcp
        export MONARCH_CONFIGS_PATH=$CONFIGS_FOLDER/$CONFIG_FILE

        echo $MONARCH_CONFIGS_PATH

        rm -r $SCRATCH/middleware_output

        module load Python/3.9.5 # for slurm to use python correct version
        module load Boost/1.76.0 CUDA/12.4.0 hwloc/2.4.1 NCCL/2.10.3 cuDNN/8.2.1 cmake/3.21.3 GCCcore/10.3.0 GDB
        source /projects/I20240002/andrelucena/tensorflow-venv2/bin/activate

        export PYTHONPATH=$PYTHONPATH:$SCRATCH/ScriptVault/TFScripts/models/official-models-2.1.0

        echo $WRKS_ADDRS

        LOG_PATH="/tmp/log_$TASK_ID.txt"

        echo "About to run $pwd"
        #export HG_LOG_SUBSYS=hg #cls,ctx,hg
        export HG_LOG_LEVEL=warning
        export FI_LOG_LEVEL=warning
        #export FI_LOG_PROVIDER=rxm
        
        LD_PRELOAD=$MONARCH_DIR/libmonarch.so $SCRIPT_DIR/nls_replication_test $REPLICATOR
        
        mkdir -p /projects/I20240002/andrelucena/middleware_output/debugger
        mv /tmp/middleware_output/debugger/* /projects/I20240002/andrelucena/middleware_output/debugger
fi