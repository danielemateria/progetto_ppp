#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>
#include <mpi.h>
#include "wave_common.h"

// azzera i tre array e pone a 1.0 la parte del quadrato iniziale che cade nelle righe di questo rank.
// Gli array sono allocati con malloc, quindi l'azzeramento esplicito e' necessario: colonne 0 e N-1,
// righe di bordo globale e ghost dei rank ai bordi (che con MPI_PROC_NULL non ricevono nulla) non
// vengono mai scritte e devono valere zero.
void initialize_local_rows(double *u_curr, double *u_old, double *u_new, int N, int lrows, int rank) {
    for(int k = 0; k < (lrows + 2) * N; ++k) {
        u_old[k] = u_curr[k] = u_new[k] = 0.0;
    }

    int side = 2 * (N/20);
    int r0 = (N - side) / 2;

    for(int i = 1; i <= lrows; ++i) {
        int g = rank * lrows + (i - 1);
        if(g >= r0 && g < r0 + side) {
            for(int j = r0; j < r0 + side; ++j) {
                int idx = IDX(i, j, N);
                u_curr[idx] = u_old[idx] = 1.0;
            }
        }
    }
}

int main(int argc, char* argv[]) {
    // inizializzazione MPI
    int rank, size;
    MPI_Init(&argc, &argv);

    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    assert(argc == 3);
    int N = atoi(argv[1]);
    int nsteps = atoi(argv[2]);
    // verifico che N sia uno dei valori in {512, 1024, 2048}
    assert(N == 512 || N == 1024 || N == 2048);
    int lrows = N / size; /* righe possedute da questo rank */
    assert(N % size == 0 && lrows >= 2); //condizione che ogni rank deve avere almeno due righe
    assert(nsteps > 0 && nsteps % L2_EVERY == 0);

    if(rank == 0) {
        puts("---------------------------------------");
        printf("Wave versione MPI con N=%d e nsteps=%d\nCi sono %d processi.\n", N, nsteps, size);
    }
    
    // malloc non inizializza la memoria: l'azzeramento avviene in initialize_local_rows
    double *u_old = (double*) malloc((lrows + 2) * N * sizeof(double));
    double *u_curr = (double*) malloc((lrows + 2) * N * sizeof(double));
    double *u_new = (double*) malloc((lrows + 2) * N * sizeof(double));
    assert(u_old && u_curr && u_new);

    initialize_local_rows(u_curr, u_old, u_new, N, lrows, rank);

    /* up e down non sono definiti ai bordi globali */
    /* quindi i rank 0 e size - 1 avranno MPI_PROC_NULL al posto di up e down, rispettivamente */
    int up = rank > 0 ? rank - 1 : MPI_PROC_NULL;
    int down = rank < size - 1 ? rank + 1 : MPI_PROC_NULL;

    /* il bordo globale non si aggiorna */
    int first = rank == 0 ? 2 : 1;
    int last = rank == size - 1 ? lrows - 1 : lrows;

    /* impongo questa barriera così che tutti i processi partano insieme */
    MPI_Barrier(MPI_COMM_WORLD);
    
    // tempo totale di esecuzione
    double tev_start = MPI_Wtime();

    // tempo di attesa accumulato sulle MPI_Sendrecv
    double time_wait = 0;

    for(int step = 1; step <= nsteps; ++step) {
        double time_wait_start = MPI_Wtime();
        MPI_Sendrecv(&u_curr[IDX(1, 0, N)], N, MPI_DOUBLE, up, 0, 
                     &u_curr[IDX(lrows + 1, 0, N)], N, MPI_DOUBLE, down, 0, 
                    MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        MPI_Sendrecv(&u_curr[IDX(lrows, 0, N)], N, MPI_DOUBLE, down, 1,
                     &u_curr[IDX(0, 0, N)], N, MPI_DOUBLE, up, 1,
                    MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        time_wait += (MPI_Wtime() - time_wait_start) * 1e3;

        for(int i = first; i <= last; ++i) {
            update_row(u_new, u_curr, u_old, i, N);
        }

        // rotazione puntatori, niente copie
        double* tmp = u_old;
        u_old = u_curr;
        u_curr = u_new;
        u_new = tmp;

        if(step % L2_EVERY == 0) {
            double local = 0, global;
            for(int i = 1; i <= lrows; ++i) {
                for(int j = 0; j < N; ++j) {
                    double curr = u_curr[IDX(i, j, N)];
                    local += curr * curr;
                }
            }

            MPI_Allreduce(&local, &global, 1, MPI_DOUBLE, MPI_SUM, MPI_COMM_WORLD);
            if(rank == 0) {
                printf("step %d norma %.10f\n", step, sqrt(global));
            }
        }
    }

    // acquisizione tempi di esecuzione e di attesa
    double tend_ms = ((MPI_Wtime() - tev_start) * 1e3), tmax_ms;
    MPI_Reduce(&tend_ms, &tmax_ms, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    if(rank == 0) printf("Total time: %.6f ms\n", tmax_ms);

    double time_wait_max;
    MPI_Reduce(&time_wait, &time_wait_max, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    if(rank == 0) printf("Wait time: %.6f ms\n", time_wait_max);

    // MPI_Finalize e free della memoria allocata
    free(u_old);
    free(u_curr);
    free(u_new);
    MPI_Finalize();
    return 0;
}