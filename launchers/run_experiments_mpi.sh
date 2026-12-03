#!/bin/bash
#SBATCH --nodes=1
#SBATCH --ntasks=8
#SBATCH --job-name=wave_mpi
#SBATCH --output=logs/wave_mpi_%j.out
#SBATCH --error=logs/wave_mpi_%j.err
set -eu

. /etc/profile.d/modules.sh
module load gcc/13
module load mpi/openmpi
make wave_mpi

for run in {1..10}; do
    echo "Esecuzione $run"
    # Open MPI dei pacchetti Rocky non ha il supporto PMI di Slurm: srun diretto non funziona,
    # si usa mpirun dentro l'allocazione. Un solo nodo (--nodes=1), come per il confronto a 8 core.
    for N in 512 1024 2048; do
        for P in 1 2 4 8; do
            mpirun -np "$P" --bind-to core ./wave_mpi "$N" 10000
        done
    done
    echo ""
done