/* knn_core.h -- the serial kernel of all-kNN, shared by Parts 1, 2 and 3.
 *
 * Layout everywhere: a block of m points in d dimensions is d x m,
 * column-major, as read_share/personal_share give it: point i is
 * X[i*d .. i*d + d-1].
 *
 * The k best of point i are kept in bd[i*k .. i*k+k-1] (squared distances)
 * and bi[i*k .. i*k+k-1] (global, 0-based indices), as a MAX-heap: bd[i*k]
 * is the worst of the k kept so far.
 */
#ifndef KNN_CORE_H
#define KNN_CORE_H

#include <stdint.h>

/* Fill the k-best lists of m points with +inf / -1 (call ONCE, before the ring). */
void knn_init(double *bd, int64_t *bi, int64_t m, int k);

/* nrm[i] = ||x_i||^2 for the m points of X (d x m). */
void sq_norms(const double *X, int64_t m, int64_t d, double *nrm);

/* Update the k best of the m_q points of Q with the m_c candidates of C.
 * Q, C: d x m_q and d x m_c.  nq, nc: their squared norms.
 * first_q, first_c: global index of the first point of Q and of C.
 * G: workspace of at least m_c * BS doubles.  Q is processed in tiles of
 * BS points, so G never holds more than m_c x BS distances.            */
void update_knn(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                const double *C, const double *nc, int64_t m_c, int64_t first_c,
                int64_t d, int k, double *G, int64_t BS,
                double *bd, int64_t *bi);

/* For each of m points: sort its k pairs by increasing distance, then
 * bd <- sqrt(bd).  bi stays 0-based: write_knn (knnio.h) makes it 1-based
 * in the file.  Call ONCE, at the end.                                     */
void knn_finalize(double *bd, int64_t *bi, int64_t m, int k);

#endif
