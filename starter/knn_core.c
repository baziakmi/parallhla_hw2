/* knn_core.c -- the serial kernel of all-kNN.  See knn_core.h. */
#include <math.h>
#include <cblas.h>
#include "knn_core.h"

void knn_init(double *bd, int64_t *bi, int64_t m, int k) {
  for (int64_t i = 0; i < m * k; i++) { bd[i] = INFINITY; bi[i] = -1; }
}

void sq_norms(const double *X, int64_t m, int64_t d, double *nrm) {
  for (int64_t i = 0; i < m; i++) {
    const double *x = X + i * d;
    double s = 0;
    for (int64_t j = 0; j < d; j++) s += x[j] * x[j];
    nrm[i] = s;
  }
}

/* The root of the max-heap (bd[0], bi[0]) was just replaced: move it down
 * until every parent is >= its children again.  Children of x: 2x+1, 2x+2. */
static void sift_down(double *bd, int64_t *bi, int k) {
  int x = 0;
  for (;;) {
    int l = 2 * x + 1, r = l + 1, big = x;
    if (l < k && bd[l] > bd[big]) big = l;
    if (r < k && bd[r] > bd[big]) big = r;
    if (big == x) return;                    /* heap is in order again */
    double td = bd[x]; bd[x] = bd[big]; bd[big] = td;   /* swap the pair: */
    int64_t ti = bi[x]; bi[x] = bi[big]; bi[big] = ti;  /* dist AND index */
    x = big;
  }
}

void update_knn(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                const double *C, const double *nc, int64_t m_c, int64_t first_c,
                int64_t d, int k, double *G, int64_t BS,
                double *bd, int64_t *bi) {
  for (int64_t t = 0; t < m_q; t += BS) {
    int64_t bs = (m_q - t < BS) ? m_q - t : BS;

    /* G (m_c x bs) = -2 * C^T * Q_tile.  Column a of G holds the m_c
     * products of query t+a with all candidates: contiguous in memory. */
    cblas_dgemm(CblasColMajor, CblasTrans, CblasNoTrans,
                (int)m_c, (int)bs, (int)d,
                -2.0, C, (int)d,
                      Q + t * d, (int)d,
                 0.0, G, (int)m_c);

    for (int64_t a = 0; a < bs; a++) {
      int64_t local  = t + a;
      int64_t global = first_q + local;
      double  *bdl = bd + local * k;
      int64_t *bil = bi + local * k;
      const double *g = G + a * m_c;
      double nql = nq[local];

      for (int64_t b = 0; b < m_c; b++) {
        int64_t jglobal = first_c + b;
        if (jglobal == global) continue;        /* not its own neighbor */
        double d2 = nql + nc[b] + g[b];
        if (d2 < 0) d2 = 0;                     /* round-off */
        if (d2 < bdl[0]) {                      /* beats the worst kept */
          bdl[0] = d2; bil[0] = jglobal;
          sift_down(bdl, bil, k);
        }
      }
    }
  }
}

void knn_finalize(double *bd, int64_t *bi, int64_t m, int k) {
  for (int64_t i = 0; i < m; i++) {
    double  *d = bd + i * k;
    int64_t *x = bi + i * k;
    for (int r = 1; r < k; r++) {               /* insertion sort, pairs */
      double dv = d[r]; int64_t xv = x[r];
      int s = r - 1;
      while (s >= 0 && d[s] > dv) { d[s + 1] = d[s]; x[s + 1] = x[s]; s--; }
      d[s + 1] = dv; x[s + 1] = xv;
    }
    for (int r = 0; r < k; r++) d[r] = sqrt(d[r]);   /* idx stays 0-based: */
                                       /* write_knn adds the +1 */
  }
}
