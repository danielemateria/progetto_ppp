#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <math.h>
#include <mpi.h>
#include <omp.h>
#include "wave_common.h"

// azzera i tre array e pone a 1.0 la parte del quadrato iniziale che cade nelle righe di questo rank.
// Gli array sono allocati con malloc, quindi l'azzeramento esplicito e' necessario: colonne 0 e N-1,
// righe di bordo globale e ghost dei rank ai bordi (che con MPI_PROC_NULL non ricevono nulla) non
// vengono mai scritte e devono valere zero.
void initialize_local_rows(double *u_curr, double *u_old, double *u_new, int N, int lrows, int rank) {
    // Azzeramento parallelo per righe con schedule(static), come il ciclo principale
    #pragma omp parallel for schedule(static)
    for(int i = 0; i <= lrows + 1; ++i) {
        for(int j = 0; j < N; ++j) {
            int idx = IDX(i, j, N);
            u_old[idx] = u_curr[idx] = u_new[idx] = 0.0;
        }
    }

    // il quadrato tocca poche righe: basta un ciclo seriale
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
    // inizializzazione OpenMP ed MPI
    int rank, size;

    int provided;
    MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided);
    if (provided < MPI_THREAD_FUNNELED) {
        fprintf(stderr, "MPI non supporta MPI_THREAD_FUNNELED\n");
        MPI_Abort(MPI_COMM_WORLD, 1);
    }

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
        int nthreads = omp_get_max_threads();
        puts("---------------------------------------");
        printf("Wave versione ibrida MPI+OpenMP con N=%d e nsteps=%d\nCi sono %d processi, con %d thread OpenMP.\n", \
                N, nsteps, size, nthreads);
    }
    
    // malloc e non calloc: con calloc non si controlla quale thread tocca per primo le pagine
    // (le azzera il thread master o, per blocchi grandi, il kernel quando vengono lette);
    // con malloc il primo accesso e' l'azzeramento parallelo in initialize_local_rows
    double *u_old = (double*) malloc((lrows + 2) * N * sizeof(double));
    double *u_curr = (double*) malloc((lrows + 2) * N * sizeof(double));
    double *u_new = (double*) malloc((lrows + 2) * N * sizeof(double));
    assert(u_old && u_curr && u_new);

    initialize_local_rows(u_curr, u_old, u_new, N, lrows, rank);

    /* up e down non sono definiti ai bordi globali */
    /* quindi i rank 0 e size - 1 avranno MPI_PROC_NULL al posto di up e down, rispettivamente */    int up = rank > 0 ? rank - 1 : MPI_PROC_NULL;
    int down = rank < size - 1 ? rank + 1 : MPI_PROC_NULL;

    /* il bordo globale non si aggiorna */
    int first = rank == 0 ? 2 : 1;
    int last = rank == size - 1 ? lrows - 1 : lrows;

    /* righe che non dipendono dalle ghost (2..lrows-1), nei limiti del bordo globale */
    int inner_first = first > 2 ? first : 2;
    int inner_last = last < lrows - 1 ? last : lrows - 1;

    /* impongo questa barriera così che tutti i processi partano insieme */
    MPI_Barrier(MPI_COMM_WORLD);
    double tev_start = MPI_Wtime();

    // accumulatore per misurare i tempi totali di attesa su MPI_Waitall
    double time_wait = 0;

    for(int step = 1; step <= nsteps; ++step) {
        MPI_Request requests[4];
        MPI_Irecv(&u_curr[IDX(lrows + 1, 0, N)], N, MPI_DOUBLE, down, 0, MPI_COMM_WORLD, &requests[0]);  /* ghost_bot <- sotto */
        MPI_Irecv(&u_curr[IDX(0, 0, N)],         N, MPI_DOUBLE, up,   1, MPI_COMM_WORLD, &requests[1]);  /* ghost_top <- sopra */
        MPI_Isend(&u_curr[IDX(1, 0, N)],         N, MPI_DOUBLE, up,   0, MPI_COMM_WORLD, &requests[2]);  /* riga 1     -> sopra */
        MPI_Isend(&u_curr[IDX(lrows, 0, N)],     N, MPI_DOUBLE, down, 1, MPI_COMM_WORLD, &requests[3]);  /* riga lrows -> sotto */

        // righe interne: non leggono le ghost, si calcolano mentre i messaggi sono in transito.
        // schedule(static): ogni riga costa uguale, quindi blocchi fissi decisi in anticipo
        // bilanciano il carico senza l'overhead di un'assegnazione dinamica
        #pragma omp parallel for schedule(static)
        for(int i = inner_first; i <= inner_last; ++i) {
            update_row(u_new, u_curr, u_old, i, N);
        }

        double tw_start = MPI_Wtime();
        MPI_Waitall(4, requests, MPI_STATUSES_IGNORE);
        time_wait += (MPI_Wtime() - tw_start) * 1e3;

        // righe di confine locali (1 e lrows): leggono le ghost, solo dopo Waitall
        if(first == 1) update_row(u_new, u_curr, u_old, 1, N);
        if(last == lrows) update_row(u_new, u_curr, u_old, lrows, N);

        // rotazione puntatori, niente copie
        double* tmp = u_old;
        u_old = u_curr;
        u_curr = u_new;
        u_new = tmp;

        if(step % L2_EVERY == 0) {
            double local = 0, global;
            // ogni thread accumula le proprie righe in una copia privata di local, che reduction
            // somma al termine della regione. MPI_Allreduce resta fuori, eseguita dal solo master
            #pragma omp parallel for schedule(static) reduction(+:local)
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