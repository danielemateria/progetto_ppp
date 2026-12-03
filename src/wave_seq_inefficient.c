#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <math.h>
#define L2_EVERY 100

// funzione per restituire il wall time in secondi
static inline double wall_time(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void initialize_grids(double **u_curr, double **u_old, double **u_new, int N) {
    int square_size = 2 * (N/20);

    for(int i = 0; i < N; ++i) {
        for(int j = 0; j < N; ++j) {
            u_old[i][j] = u_new[i][j] = u_curr[i][j] = 0.0;
        }
    }

    assert((N - square_size) % 2 == 0);
    int r0 = (N - square_size) / 2;
    for(int i = 0; i < square_size; ++i) {
        for(int j = 0; j < square_size; ++j) {
            u_old[i + r0][j + r0] = u_curr[i + r0][j + r0] = 1.0;
        }
    }
}

double l2_norm(double **u_curr, int N) {
    double sum = 0;
    for(int i = 0; i < N; ++i) {
        for(int j = 0; j < N; ++j) {
            sum += pow(u_curr[i][j], 2);
        }
    }
    return sqrt(sum);
}

int main(int argc, char* argv[]) {
    assert(argc == 3);
    int N = atoi(argv[1]);
    int nsteps = atoi(argv[2]);
    // verifico che N sia uno dei valori in {512, 1024, 2048}
    assert(N == 512 || N == 1024 || N == 2048);
    assert(nsteps > 0 && nsteps % L2_EVERY == 0);

    double **u_old;
    double **u_curr; 
    double **u_new;

    u_old = (double**) malloc(sizeof(double*) * N);
    u_curr = (double**) malloc(sizeof(double*) * N);
    u_new = (double**) malloc(sizeof(double*) * N);

    for(int i = 0; i < N; ++i) {
        u_old[i] = (double*) malloc(sizeof(double) * N);
        u_curr[i] = (double*) malloc(sizeof(double) * N);
        u_new[i] = (double*) malloc(sizeof(double) * N);
    }

    // inizializzazione grids
    initialize_grids(u_curr, u_old, u_new, N);

    puts("---------------------------------------");
    printf("Wave sequential inefficient con N=%d e nsteps=%d\n", N, nsteps);

    double time_start = wall_time();
    for(int step = 1; step <= nsteps; ++step) {
        // righe interne 1..N-2: le righe 0 e N-1 sono il bordo, sempre a zero
        for(int i = 1; i < N - 1; ++i) {
            for(int j = 1; j < N - 1; ++j) {
                u_new[i][j] = 2 * u_curr[i][j] - u_old[i][j]
                + 0.16 * (u_curr[i+1][j] + u_curr[i-1][j] + u_curr[i][j+1] + u_curr[i][j-1]
                - 4 * u_curr[i][j]);
            }
        }

        // rotazione puntatori, niente copie
        double** tmp = u_old;
        u_old = u_curr;
        u_curr = u_new;
        u_new = tmp;

        if(step % L2_EVERY == 0) {
            printf("step %d norma %.10f\n", step, l2_norm(u_curr, N));
        }
    }

    // tempo totale
    double total_time_ms = (wall_time() - time_start) * 1e3;
    printf("Total time: %.6f ms\n", total_time_ms);

    // free della memoria allocata
    for(int i = 0; i < N; ++i) {
        free(u_curr[i]);
        free(u_old[i]);
        free(u_new[i]);
    }
    free(u_curr);
    free(u_old);
    free(u_new);
    return 0;
}