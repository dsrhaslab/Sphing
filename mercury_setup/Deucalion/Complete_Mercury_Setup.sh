#!/bin/sh
if [ -z "$1" ]
    then
        echo "Correct usage is sh Complete_Mercury_Setup <absolute_path_to_install>"
    else
        sh Download_Mercury.sh
        export INSTALL_DIR="$1"
        sbatch Install_Mercury_Slurm.sh
fi