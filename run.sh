#!/bin/bash -l
#SBATCH --gres=gpu:a100:1
#SBATCH -p a100
#SBATCH -C a100_40
#SBATCH --time=00:20:00
#SBATCH --nodes=1

# ! On Alex !
# For debugging purposes: Create interactive compute node session with:
# salloc -N 1 --gres=gpu:a100:1 -p a100 -C a100_80 --time 4:00:00
# and run skript with "./run.sh Alex"
# For produciton run: "sbatch run.sh Alex"

TARGET=${1:-Huber}
SETUP=${2:-classic_table}
APPLICATION=${3:-game} # game/sim

chmod 0777 compile.sh

./compile.sh clean
./compile.sh $TARGET

export OMP_NUM_THREADS=3


if [ "$APPLICATION" = "game" ]; then
    ./build/billiard config_$SETUP.txt
else
    ./build/simulation config_$SETUP.txt
fi
./compile.sh clean
