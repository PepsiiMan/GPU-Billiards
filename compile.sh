#!/bin/bash -l

mkdir -p ./build

ACCELERATION=${2:-all}

if [[ $1 == "Huber" ]]; then
    module load nvhpc cuda
    #cd ./src
    #make -j 4
    cd ./build
    cmake ..
    make -j 4
    cd ..
elif [[ $1 == "Alex" ]]; then
	module load cmake cuda
    cd ./build
    cmake ..
    make -j 4
    cd ..
elif [[ $1 == "clean" ]]; then
    rm -rf ./build
else
    echo "Usage: ./compile.sh [Huber|Alex|clean] [-|benchmark]"
fi
