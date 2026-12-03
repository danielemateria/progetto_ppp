#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=1
#SBATCH --job-name=wave_seq_inefficient
#SBATCH --output=logs/wave_seq_inefficient_%j.out
#SBATCH --error=logs/wave_seq_inefficient_%j.err
set -eu

. /etc/profile.d/modules.sh
module load gcc/13
make wave_seq_inefficient

for run in {1..10}; do
    echo "Esecuzione $run"
    for N in 512 1024 2048; do
        ./wave_seq_inefficient "$N" 10000
    done
    echo ""
done