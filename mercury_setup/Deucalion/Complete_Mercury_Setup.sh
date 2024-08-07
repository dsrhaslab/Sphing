#!/bin/sh
if [ -z "$1" ]
    then
        echo "First argument is Dependency Prefix"
    else
        sh Download_Mercury.sh
        sh Install_Mercury_Slurm.sh $1
fi