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
                int64_t d, int k, double *G, int64_t BS, int64_t CB,
                double *bd, int64_t *bi) {
  int64_t cbmax = (CB > 0 && CB < m_c) ? CB : m_c;      /* candidates per tile */
  for (int64_t t = 0; t < m_q; t += BS) {
    int64_t bs = (m_q - t < BS) ? m_q - t : BS;
    for (int64_t c0 = 0; c0 < m_c; c0 += cbmax) {
      int64_t cb = (m_c - c0 < cbmax) ? m_c - c0 : cbmax;

      /* G (cb x bs) = -2 * C_chunk^T * Q_tile.  Column a of G holds the cb
       * products of query t+a with candidates c0..c0+cb-1: contiguous.  */
      cblas_dgemm(CblasColMajor, CblasTrans, CblasNoTrans,
                  (int)cb, (int)bs, (int)d,
                  -2.0, C + c0 * d, (int)d,
                        Q + t * d, (int)d,
                   0.0, G, (int)cb);

      for (int64_t a = 0; a < bs; a++) {
        int64_t local  = t + a;
        int64_t global = first_q + local;
        double  *bdl = bd + local * k;
        int64_t *bil = bi + local * k;
        const double *g = G + a * cb;
        double nql = nq[local];

        for (int64_t b = 0; b < cb; b++) {
          int64_t jglobal = first_c + c0 + b;
          if (jglobal == global) continue;      /* not its own neighbor */
          double d2 = nql + nc[c0 + b] + g[b];
          if (d2 < 0) d2 = 0;                   /* round-off */
          if (d2 < bdl[0]) {                    /* beats the worst kept */
            bdl[0] = d2; bil[0] = jglobal;
            sift_down(bdl, bil, k);
          }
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

/* ---- Part 2 ---- */

/* sift_down for a record: distances dd[0..k), indices ii[0..k) as doubles */
static void sift_down_rec(double *dd, double *ii, int k) {
  int x = 0;
  for (;;) {
    int l = 2 * x + 1, r = l + 1, big = x;
    if (l < k && dd[l] > dd[big]) big = l;
    if (r < k && dd[r] > dd[big]) big = r;
    if (big == x) return;
    double t = dd[x]; dd[x] = dd[big]; dd[big] = t;
    t = ii[x]; ii[x] = ii[big]; ii[big] = t;
    x = big;
  }
}

/* offer (d2, j) to one record */
static inline void rec_offer(double *rec, int k, double d2, double j) {
  if (d2 < rec[0]) { rec[0] = d2; rec[k] = j; sift_down_rec(rec, rec + k, k); }
}

void rec_init(double *rec, int64_t m, int k) {
  for (int64_t i = 0; i < m; i++)
    for (int r = 0; r < k; r++) { rec[i * 2 * k + r] = INFINITY; rec[i * 2 * k + k + r] = -1; }
}

void update_knn_sym(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                    const double *C, const double *nc, int64_t m_c, int64_t first_c,
                    int64_t d, int k, double *G, int64_t BS, int64_t CB, int self,
                    double *rec_q, double *rec_c) {
  int64_t cbmax = (CB > 0 && CB < m_c) ? CB : m_c;
  for (int64_t t = 0; t < m_q; t += BS) {
    int64_t bs = (m_q - t < BS) ? m_q - t : BS;
    for (int64_t c0 = 0; c0 < m_c; c0 += cbmax) {
      int64_t cb = (m_c - c0 < cbmax) ? m_c - c0 : cbmax;
      cblas_dgemm(CblasColMajor, CblasTrans, CblasNoTrans,
                  (int)cb, (int)bs, (int)d,
                  -2.0, C + c0 * d, (int)d,
                        Q + t * d, (int)d,
                   0.0, G, (int)cb);
      for (int64_t a = 0; a < bs; a++) {
        int64_t local = t + a, global = first_q + local;
        double *rq = rec_q + local * 2 * k;
        const double *g = G + a * cb;
        double nql = nq[local];
        for (int64_t b = 0; b < cb; b++) {
          int64_t jglobal = first_c + c0 + b;
          if (jglobal == global) continue;
          double d2 = nql + nc[c0 + b] + g[b];
          if (d2 < 0) d2 = 0;
          rec_offer(rq, k, d2, (double)jglobal);            /* query side    */
          if (!self)                                       /* candidate side */
            rec_offer(rec_c + (c0 + b) * 2 * k, k, d2, (double)global);
        }
      }
    }
  }
}

void rec_merge(const double *in, double *inout, int64_t m, int k) {
  for (int64_t i = 0; i < m; i++) {
    const double *a = in + i * 2 * k;
    double *b = inout + i * 2 * k;
    for (int r = 0; r < k; r++) rec_offer(b, k, a[r], a[k + r]);
  }
}

void rec_finalize(const double *rec, int64_t m, int k, double *bd, int64_t *bi) {
  for (int64_t i = 0; i < m; i++)
    for (int r = 0; r < k; r++) {
      bd[i * k + r] = rec[i * 2 * k + r];
      bi[i * k + r] = (int64_t)rec[i * 2 * k + k + r];
    }
  knn_finalize(bd, bi, m, k);                /* sort the pairs, sqrt */
}
