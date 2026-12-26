/* test_core.c -- check the kernel (knn_core.c) against a slow, obvious
 * brute force, on a small set of points, in ONE process.
 *
 *   ./test_core mnist <file.mat> <P>   first n/P points of the file
 *                                       (mnist, P = 35 -> 2000 points)
 *   ./test_core personal <AEM> <N>     first N points of your data set
 *
 * Three answers are compared:
 *   ref : slow brute force, the plain formula sum (x_t - y_t)^2, full sort
 *   (a) : update_knn once, Q = C = all points, tiles of 512
 *   (b) : the points split in 3 uneven blocks, update_knn on all 9 pairs
 *         of blocks (a "ring without MPI"), tiles of 7 queries and chunks of
 *         101 candidates (to test the last, smaller tile and chunk, and
 *         first_q != first_c)
 * Distances are compared, not indices: ties are allowed.  Each reported
 * index is also checked: its true distance must equal the reported one.
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include "knnio.h"
#include "knn_core.h"

#define K 10

static double now(void) {
  struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + 1e-9 * ts.tv_nsec;
}

static double dist2_plain(const double *x, const double *y, int64_t d) {
  double s = 0;
  for (int64_t t = 0; t < d; t++) { double e = x[t] - y[t]; s += e * e; }
  return s;
}

static int cmp_double(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return (x > y) - (x < y);
}

/* ref[i*K + r]: the r-th smallest distance from point i to the others. */
static void brute_force(const double *X, int64_t n, int64_t d, double *ref) {
  double *all = malloc(sizeof(double) * n);
  for (int64_t i = 0; i < n; i++) {
    int64_t c = 0;
    for (int64_t j = 0; j < n; j++)
      if (j != i) all[c++] = dist2_plain(X + i * d, X + j * d, d);
    qsort(all, c, sizeof(double), cmp_double);
    for (int r = 0; r < K; r++) ref[i * K + r] = sqrt(all[r]);
  }
  free(all);
}

/* Compare one answer with ref; return 1 if it passes. */
static int check(const char *name, const double *X, int64_t n, int64_t d,
                 const double *dist, const int64_t *idx, const double *ref,
                 double tol) {
  double maxdiff = 0, maxidx = 0;
  int64_t bad_idx = 0, unsorted = 0;
  for (int64_t i = 0; i < n; i++)
    for (int r = 0; r < K; r++) {
      /* compare SQUARED distances: the round-off bound is on those */
      double e = fabs(dist[i * K + r] * dist[i * K + r] - ref[i * K + r] * ref[i * K + r]);
      if (e > maxdiff) maxdiff = e;
      int64_t j = idx[i * K + r];                  /* 0-based, as write_knn wants */
      if (j < 0 || j >= n || j == i) { bad_idx++; continue; }
      double true_d = sqrt(dist2_plain(X + i * d, X + j * d, d));
      double ei = fabs(true_d * true_d - dist[i * K + r] * dist[i * K + r]);
      if (ei > maxidx) maxidx = ei;
      if (r > 0 && dist[i * K + r] < dist[i * K + r - 1]) unsorted++;
    }
  int ok = maxdiff <= tol && maxidx <= tol && bad_idx == 0 && unsorted == 0;
  printf("  %-4s max |d2 - ref2| = %.3g   max |d2 - true d2 of idx| = %.3g"
         "   bad idx = %lld   unsorted = %lld   %s\n",
         name, maxdiff, maxidx, (long long)bad_idx, (long long)unsorted,
         ok ? "PASS" : "FAIL");
  return ok;
}

int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr, "usage: %s mnist <file.mat> <P> | personal <AEM> <N>\n", argv[0]);
    return 1;
  }
  int64_t n, d, first, m;
  double *X;
  if (!strcmp(argv[1], "personal")) {
    uint64_t aem = strtoull(argv[2], NULL, 10);
    n = atoll(argv[3]); d = 64; first = 0; m = n;
    X = personal_share(aem, n, d, first, m);
  } else {
    /* rank 0 of P processes: reads only columns 0 .. n/P - 1 */
    if (read_share(argv[2], 0, atoi(argv[3]), &n, &d, &first, &m, &X)) return 1;
    n = m;                                          /* we keep only these */
  }
  printf("%s: %lld points in %lld dimensions, k = %d\n",
         argv[1], (long long)n, (long long)d, K);

  double *ref = malloc(sizeof(double) * n * K);
  double t0 = now();
  brute_force(X, n, d, ref);
  printf("  ref  slow brute force: %.2f s\n", now() - t0);

  /* Tolerance on SQUARED distances: a dot product of length d in double
   * has error up to about d * eps * ||x|| ||y||, so the formula
   * ||x||^2 + ||y||^2 - 2x'y can be off by about 4 d eps max||x||^2.
   * (Near 0 the square root magnifies this: compare squares, not roots.) */
  double *nrm = malloc(sizeof(double) * n);
  sq_norms(X, n, d, nrm);
  double maxn = 0;
  for (int64_t i = 0; i < n; i++) if (nrm[i] > maxn) maxn = nrm[i];
  double tol = 4.0 * d * 1.2e-16 * maxn;

  double  *bd = malloc(sizeof(double) * n * K);
  int64_t *bi = malloc(sizeof(int64_t) * n * K);
  int ok = 1;

  /* (a) one call */
  {
    double *G = malloc(sizeof(double) * n * 512);
    knn_init(bd, bi, n, K);
    t0 = now();
    update_knn(X, nrm, n, 0, X, nrm, n, 0, d, K, G, 512, 0, bd, bi);
    knn_finalize(bd, bi, n, K);
    printf("  (a)  update_knn, one call:  %.3f s\n", now() - t0);
    ok &= check("(a)", X, n, d, bd, bi, ref, tol);
    free(G);
  }

  /* (b) 3 uneven blocks, all 9 pairs, tiles of 7 */
  {
    int nb = 3;
    int64_t f[4];
    for (int r = 0; r <= nb; r++) f[r] = n * r / nb;  /* as read_share */
    int64_t mmax = 0;
    for (int r = 0; r < nb; r++) if (f[r + 1] - f[r] > mmax) mmax = f[r + 1] - f[r];
    int64_t BS = 7, CB = 101;          /* odd sizes: last tile and last chunk smaller */
    double *G = malloc(sizeof(double) * mmax * BS);
    knn_init(bd, bi, n, K);
    t0 = now();
    for (int q = 0; q < nb; q++)
      for (int c = 0; c < nb; c++)
        update_knn(X + f[q] * d, nrm + f[q], f[q + 1] - f[q], f[q],
                   X + f[c] * d, nrm + f[c], f[c + 1] - f[c], f[c],
                   d, K, G, BS, CB, bd + f[q] * K, bi + f[q] * K);
    knn_finalize(bd, bi, n, K);
    printf("  (b)  update_knn, 3 blocks, BS 7, CB 101:  %.3f s\n", now() - t0);
    ok &= check("(b)", X, n, d, bd, bi, ref, tol);
    free(G);
  }

  printf("tolerance %.3g: %s\n", tol, ok ? "ALL PASS" : "SOME FAIL");
  free(X); free(ref); free(nrm); free(bd); free(bi);
  return ok ? 0 : 2;
}
