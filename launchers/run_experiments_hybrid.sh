#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=8
#SBATCH --job-name=wave_hybrid
#SBATCH --output=logs/wave_hybrid_%j.out
#SBATCH --error=logs/wave_hybrid_%j.err
set -eu

. /etc/profile.d/modules.sh
module load gcc/13
module load mpi/openmpi
make wave_hybrid

# Thread OpenMP fissati ai core riservati al rank (stessa maschera di --bind-to core).
export OMP_PLACES=cores
export OMP_PROC_BIND=close

for run in {1..10}; do
    echo "Esecuzione $run"
    # Come per la versione MPI: mpirun dentro l'allocazione, un solo nodo (--nodes=1).
    # Tutte le coppie (P, T) con P*T in {1, 2, 4, 8}; ogni rank riserva T core (PE=T).
    for N in 512 1024 2048; do
        for cfg in "1 1" "2 1" "1 2" "4 1" "2 2" "1 4" "8 1" "4 2" "2 4" "1 8"; do
            set -- $cfg
            P=$1
            T=$2
            export OMP_NUM_THREADS="$T"
            echo "Configurazione: P=$P T=$T"
            mpirun -np "$P" --map-by slot:PE="$T" --bind-to core \
                -x OMP_NUM_THREADS -x OMP_PLACES -x OMP_PROC_BIND \
                ./wave_hybrid "$N" 10000
        done
    done
    echo ""
done