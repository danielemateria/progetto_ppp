#ifndef WAVE_COMMON_H
#define WAVE_COMMON_H

#define IDX(i, j, N) ((i) * (N) + (j))
#define L2_EVERY 100

// funzione di aggiornamento riga i-esima (colonne 1..N-2, le colonne 0 e N-1 restano a zero).
// restrict: i tre array sono allocazioni distinte e non si sovrappongono mai; dichiararlo lascia
// il compilatore libero di vettorizzare il ciclo senza controlli di aliasing a runtime.
static inline void update_row(double *restrict u_new, const double *restrict u_curr,
                              const double *restrict u_old, int i, int N) {
    for(int j = 1; j < N - 1; ++j) {
        int idx = IDX(i,j,N);
        double curr = u_curr[idx];
        u_new[idx] = 2 * curr - u_old[idx]
          + 0.16 * (u_curr[IDX(i+1, j, N)] + u_curr[IDX(i-1,j,N)] + u_curr[IDX(i,j+1,N)] + u_curr[IDX(i,j-1,N)]
          - 4 * curr);
    }
}

#endif
