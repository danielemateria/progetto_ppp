Progetto di "Principi della Programmazione Parallela".

Corso di laurea Magistrale in Informatica, Università di Catania. Anno accademico 2025-26.

Simulazione dell'equazione delle onde 2D, con una versione sequenziale, una MPI e una ibrida MPI+OpenMP.
La relazione è in `relazione.pdf`.

## Contenuto

| Percorso | Contenuto |
|---|---|
| `src/wave_seq.c` | versione sequenziale, riferimento per correttezza e speedup |
| `src/wave_mpi.c` | versione MPI con scambio bloccante degli halo (`MPI_Sendrecv`) |
| `src/wave_hybrid.c` | versione ibrida MPI+OpenMP con scambio non bloccante (latency hiding) |
| `src/wave_seq_inefficient.c` | versione sequenziale volutamente inefficiente, compilata con `-O0` |
| `src/wave_common.h` | funzione di aggiornamento comune alle tre versioni |
| `launchers/` | script Slurm che compilano ed eseguono tutte le configurazioni, 10 volte ciascuna |
| `logs/` | output delle esecuzioni usate nella relazione |
| `Makefile` | compilazione di tutte le versioni |

## Compilazione ed esecuzione

Gli esperimenti sono stati eseguiti sul cluster Slurm simulato con Docker di
[fvitello/slurm-docker-cluster](https://github.com/fvitello/slurm-docker-cluster).

Gli script usano i moduli `gcc/13` e `mpi/openmpi` del cluster e vanno sottomessi dalla cartella principale,
dove si trovano il `Makefile` e la cartella `logs/`:

```bash
sbatch launchers/run_experiments_seq.sh
sbatch launchers/run_experiments_mpi.sh
sbatch launchers/run_experiments_hybrid.sh
sbatch launchers/run_experiments_seq_inefficient.sh
```

Ogni script compila la propria versione con `make` e scrive l'output in `logs/<versione>_<jobid>.out`.
Per compilare a mano:

```bash
module load gcc/13 mpi/openmpi
make
```

Un singolo programma si lancia con `./wave_seq <N> <passi>`, o con `mpirun -np <p> ./wave_mpi <N> <passi>` per le
versioni parallele. Per la versione ibrida il numero di thread per processo si imposta con `OMP_NUM_THREADS`
(lo script usa anche le opzioni di binding di `mpirun`). Nella relazione si usano `N` in {512, 1024, 2048} e 10000 passi.
