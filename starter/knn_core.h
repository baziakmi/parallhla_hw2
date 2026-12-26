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
 * G: workspace of at least min(m_c, CB) * BS doubles.  Q is processed in
 * tiles of BS points and C in chunks of CB points (CB <= 0: all of C at
 * once), so G never holds more than CB x BS distances: with CB fixed, the
 * tile has the same size, and fits the cache the same way, for every p.  */
void update_knn(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                const double *C, const double *nc, int64_t m_c, int64_t first_c,
                int64_t d, int k, double *G, int64_t BS, int64_t CB,
                double *bd, int64_t *bi);

/* For each of m points: sort its k pairs by increasing distance, then
 * bd <- sqrt(bd).  bi stays 0-based: write_knn (knnio.h) makes it 1-based
 * in the file.  Call ONCE, at the end.                                     */
void knn_finalize(double *bd, int64_t *bi, int64_t m, int k);

/* ---- Part 2: every distance once, k-best kept for ALL n points ----
 * A "record" of one point is 2k doubles: rec[0..k) squared distances,
 * rec[k..2k) global indices stored as doubles (exact up to 2^53), as a
 * max-heap on the distances.  All records are doubles, so one MPI datatype
 * (MPI_Type_contiguous(2k, MPI_DOUBLE)) carries them.                      */

/* Fill m records with +inf / -1. */
void rec_init(double *rec, int64_t m, int k);

/* Like update_knn, but each distance updates BOTH sides: the record of the
 * query (rec_q, m_q records) and the record of the candidate (rec_c, m_c
 * records).  self = 1 when C is Q itself (round 0): then only the query
 * side is updated, because both (a,b) and (b,a) are computed anyway.     */
void update_knn_sym(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                    const double *C, const double *nc, int64_t m_c, int64_t first_c,
                    int64_t d, int k, double *G, int64_t BS, int64_t CB, int self,
                    double *rec_q, double *rec_c);

/* inout[i] <- the k best of in[i] and inout[i], for m records. */
void rec_merge(const double *in, double *inout, int64_t m, int k);

/* m records -> sorted bd (distances, sqrt) and bi (0-based int64), m x k. */
void rec_finalize(const double *rec, int64_t m, int k, double *bd, int64_t *bi);

#endif
