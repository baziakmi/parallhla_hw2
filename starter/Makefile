# Makefile -- Homework 2, all-kNN with MPI.
# On Aristotle, load the tools first:  source /mnt/apps/share/pds-data/sw/env.sh
#
#   make            builds knn, test_core and the starter's readdata
#   make knn        only the program of Parts 1-3
#   make clean
#
# knnio.c / knnio.h / readdata.c are the template's files: keep them as they are.

CC     = mpicc
CFLAGS = -O3 -Wall
LIBS   = -lmatio -lhdf5 -lopenblas -lm

all: knn test_core readdata

# Parts 1, 2, 3:  srun ./knn <data> <part> [options]
knn: knn.c knn_core.c knnio.c knn_core.h knnio.h
	$(CC) $(CFLAGS) -o $@ knn.c knn_core.c knnio.c $(LIBS)

# the serial kernel against a slow brute force (one process)
test_core: test_core.c knn_core.c knnio.c knn_core.h knnio.h
	$(CC) $(CFLAGS) -o $@ test_core.c knn_core.c knnio.c $(LIBS)

# the starter's first program (reads the data, writes a test file)
readdata: readdata.c knnio.c knnio.h
	$(CC) $(CFLAGS) -o $@ readdata.c knnio.c $(LIBS)

clean:
	rm -f knn test_core readdata

.PHONY: all clean
