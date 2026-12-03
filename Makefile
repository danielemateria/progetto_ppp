CFLAGS += -std=c11 -D_POSIX_C_SOURCE=200809L -O3 -Wall -Wextra -fopenmp
LDLIBS += -lm
MPICC ?= mpicc

# la versione inefficiente usa flag propri: nessuna ottimizzazione (-O0) e niente OpenMP
INEFF_CFLAGS := -std=c11 -D_POSIX_C_SOURCE=200809L -O0

# sorgenti in src/, eseguibili nella cartella principale (da cui si lanciano gli script)
SRC := src
BINS := $(notdir $(basename $(wildcard $(SRC)/wave_*.c)))
MPI_BINS := wave_mpi wave_hybrid
INEFF_BIN := wave_seq_inefficient

all: $(BINS)

# Ogni binario dipende anche dal Makefile, cosi' una modifica ai flag ricompila tutto;
# quelli ottimizzati anche dall'header comune con la funzione di aggiornamento.
# Le regole usano $< (solo il .c) perche' header e Makefile non vanno passati al compilatore.
# wave_seq si compila con cc, le versioni MPI con mpicc (modulo mpi/openmpi).
$(filter-out $(MPI_BINS) $(INEFF_BIN),$(BINS)): %: $(SRC)/%.c $(SRC)/wave_common.h Makefile
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< $(LDLIBS) -o $@

$(MPI_BINS): %: $(SRC)/%.c $(SRC)/wave_common.h Makefile
	$(MPICC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) $< $(LDLIBS) -o $@

# wave_seq_inefficient non include wave_common.h
$(INEFF_BIN): %: $(SRC)/%.c Makefile
	$(CC) $(INEFF_CFLAGS) $< $(LDLIBS) -o $@

clean:
	rm -f $(BINS)

.PHONY: all clean
