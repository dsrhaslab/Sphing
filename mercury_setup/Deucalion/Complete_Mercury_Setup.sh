#!/bin/sh
if [ -z "$1" ]
    then
        echo "sh Complete_Mercury_Setup.sh <absolute_path_to_install>"
    else
        sh Download_Mercury.sh
        sh Install_Mercury_Slurm.sh $1
fi