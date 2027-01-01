/* knn.c -- all-kNN with MPI.  Part 1: a ring that hides its communication.
 *
 *   srun ./knn <data> <part> [options]
 *
 *   <data>   mnist | sift1m | gist1m        (read from /mnt/apps/share/pds-data)
 *            personal                        (generated from -a AEM)
 *            path/to/file.mat                (any file in the same format)
 *   <part>   1: ring, every distance twice
 *            2: every distance once, k-best of ALL n points in every process,
 *               one reduction at the end
 *            3: every distance once, the answers travel with the data:
 *               each block carries "post-its" (the k-best found for its
 *               points by the others); they go home at the end
 *
 * Part 3 in detail.  Rounds and block pairs as in Part 2.  A process keeps
 * the k-best of its own points (myrec) and, for the block it holds now, a
 * fresh set of post-its Dcur.  The post-its of a block follow the points
 * ONE ROUND BEHIND, because they change while we compute:
 *   round r:  Irecv/Isend the points (as Part 1)
 *             [the block's older post-its arrive meanwhile into Ain]
 *             compute: own points -> myrec, visiting points -> Dcur
 *             end: Dcur <- merge(Ain, Dcur); Isend Dcur to the right,
 *                  Irecv the next block's older post-its into Ain
 *   last round: Dcur goes home to the block's owner, which merges it into
 *               myrec: the only message that nothing hides (m x 2k doubles).
 *
 *   -a AEM    your AEM, for personal
 *   -n N      personal: only the first N points (small local tests)
 *   -o FILE   output .mat (default $SCRATCH/knn-<data>.mat); -o none: no output
 *   -m MODE   both (default) | comp (computation only) | comm (communication only)
 *             comp and comm give wrong answers on purpose: they are for timing,
 *             and write no output
 *   -b BS     queries per tile of update_knn (default 512)
 *   -c CB     candidates per tile (default 0: the whole block).  The tile of
 *             distances G is CB x BS doubles: keep it small enough for the
 *             cache (measured: 8192 x 16 = 1 MB is 2.4x faster than 33 MB)
 *   -v        verify: process 0 recomputes everything serially and compares
 *             (small n only)
 *
 * Every process keeps (memory, in doubles):
 *   Q      its own points                         m x d      never leave
 *   bufA,
 *   bufB   two buffers for visiting blocks        mmax x d   double buffering
 *   nq,nc  squared norms of Q and of the block    m, mmax
 *   G      one tile of products                   mmax x BS
 *   bd,bi  the k best of its own points           m x k      (+ m x k int64)
 *
 * Ring, p processes, round r = 0 .. p-1:
 *   cur  = block of process (rank - r) mod p      (round 0: Q itself)
 *   if r < p-1:  Irecv next block from the left into nxt,
 *                Isend cur to the right
 *   update_knn(Q, cur)                             <- the messages move meanwhile
 *   if r < p-1:  Waitall; cur <- nxt; nxt <- a free buffer
 */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <math.h>
#include <getopt.h>
#include "knnio.h"
#include "knn_core.h"

#define K 10
#define DATADIR "/mnt/apps/share/pds-data"

enum { BOTH, COMP, COMM };

static int rank, p;

/* Part 2: the user reduction.  One element = one record of 2k doubles. */
static void merge_op(void *in, void *inout, int *len, MPI_Datatype *dt) {
  (void)dt;
  rec_merge((const double *)in, (double *)inout, *len, K);
}

static void die(const char *msg) {
  if (rank == 0) fprintf(stderr, "knn: %s\n", msg);
  MPI_Abort(MPI_COMM_WORLD, 1);
}

/* first point and number of points of process r (as read_share) */
static int64_t first_of(int64_t n, int r) { return n * r / p; }
static int64_t size_of(int64_t n, int r)  { return n * (r + 1) / p - n * r / p; }

int main(int argc, char **argv) {
  int provided;
  MPI_Init_thread(&argc, &argv, MPI_THREAD_MULTIPLE, &provided);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &p);

  /* ---- arguments ---- */
  uint64_t aem = 0; int have_aem = 0;
  int64_t nsmall = 0, BS = 512, CB = 0;
  const char *out = NULL;
  int mode = BOTH, verify = 0, opt;
  while ((opt = getopt(argc, argv, "a:n:o:m:b:c:v")) != -1) {
    switch (opt) {
      case 'a': aem = strtoull(optarg, NULL, 10); have_aem = 1; break;
      case 'n': nsmall = atoll(optarg); break;
      case 'o': out = optarg; break;
      case 'm': mode = !strcmp(optarg, "comp") ? COMP : !strcmp(optarg, "comm") ? COMM : BOTH; break;
      case 'b': BS = atoll(optarg); break;
      case 'c': CB = atoll(optarg); break;
      case 'v': verify = 1; break;
      default:  die("usage: knn <data> <part> [-a AEM] [-n N] [-o FILE|none] "
                    "[-m both|comp|comm] [-b BS] [-c CB] [-v]");
    }
  }
  if (argc - optind != 2) die("usage: knn <data> <part> [options]");
  const char *data = argv[optind];
  int part = atoi(argv[optind + 1]);
  if (part < 1 || part > 3) die("part must be 1, 2 or 3");

  const char *mstr = mode == BOTH ? "both" : mode == COMP ? "comp" : "comm";
  const char *ap = getenv("MPIR_CVAR_ASYNC_PROGRESS");
  int thread = ap && atoi(ap) == 1;
  if (rank == 0 && thread && provided < MPI_THREAD_MULTIPLE)
    fprintf(stderr, "knn: WARNING: progress thread asked for, but MPI gave thread level %d,"
                    " not MPI_THREAD_MULTIPLE\n", provided);

  /* ---- read (or generate) my share; not timed ---- */
  int64_t n, d, first, m;
  double *Q;
  int personal = !strcmp(data, "personal");
  char path[1024];
  if (personal) {
    if (!have_aem) die("personal needs -a AEM");
    n = nsmall > 0 ? nsmall : (int64_t)1 << 19;
    d = 64;
    first = first_of(n, rank); m = size_of(n, rank);
    Q = personal_share(aem, n, d, first, m);
  } else {
    if (strstr(data, ".mat")) snprintf(path, sizeof path, "%s", data);
    else snprintf(path, sizeof path, "%s/%s.mat", DATADIR, data);
    if (read_share(path, rank, p, &n, &d, &first, &m, &Q)) die("cannot read the data");
  }
  if (!Q) die("out of memory for the data");

  int64_t mmax = (n + p - 1) / p;                      /* largest block: ceil(n/p) */
  if (mmax * d > INT_MAX) die("a block is too large for one MPI message");

  /* ---- memory ---- */
  double  *bufA = malloc(sizeof(double) * mmax * d);
  double  *bufB = malloc(sizeof(double) * mmax * d);
  double  *nq   = malloc(sizeof(double) * m);
  double  *nc   = malloc(sizeof(double) * mmax);
  int64_t gc = (CB > 0 && CB < mmax) ? CB : mmax;    /* rows of the tile G */
  double  *G    = malloc(sizeof(double) * gc * BS);
  double  *bd   = malloc(sizeof(double) * m * K);
  int64_t *bi   = malloc(sizeof(int64_t) * m * K);
  if (!bufA || !bufB || !nq || !nc || !G || !bd || !bi) die("out of memory");

  /* Part 2: records (k-best) for ALL n points, and the reduction */
  double *rec = NULL, *myrec = NULL;
  MPI_Datatype rectype; MPI_Op mergeop; int *rcnt = NULL;
  if (part >= 2) {
    MPI_Type_contiguous(2 * K, MPI_DOUBLE, &rectype);
    MPI_Type_commit(&rectype);
  }
  if (part == 2) {
    rec   = malloc(sizeof(double) * n * 2 * K);
    myrec = malloc(sizeof(double) * m * 2 * K);
    rcnt  = malloc(sizeof(int) * p);
    if (!rec || !myrec || !rcnt) die("out of memory for the k-best of all n points");
    for (int r = 0; r < p; r++) rcnt[r] = (int)size_of(n, r);
    MPI_Op_create(merge_op, 1 /* commutative */, &mergeop);
  }

  /* Part 3: my own k-best, and three post-it sets of one block each */
  double *Dcur = NULL, *Dsend = NULL, *Ain = NULL;
  if (part == 3) {
    myrec = malloc(sizeof(double) * m * 2 * K);
    Dcur  = malloc(sizeof(double) * mmax * 2 * K);
    Dsend = malloc(sizeof(double) * mmax * 2 * K);
    Ain   = malloc(sizeof(double) * mmax * 2 * K);
    if (!myrec || !Dcur || !Dsend || !Ain) die("out of memory for the post-its");
  }

  if (rank == 0) {
    const char *job = getenv("SLURM_JOB_ID"), *step = getenv("SLURM_STEP_ID");
    printf("knn: job %s step %s: %s, n = %lld, d = %lld, k = %d, part %d, p = %d, "
           "thread %d, mode %s, BS = %lld, CB = %lld\n", job ? job : "-", step ? step : "-",
           data, (long long)n, (long long)d, K, part, p, thread, mstr, (long long)BS,
           (long long)gc);
    double kb = part == 1 ? 16.0 * m * K                         /* own k-best        */
              : part == 2 ? 16.0 * (n + 2 * m) * K               /* all n, + own      */
              :             16.0 * (2 * m + 3 * mmax) * K;       /* own + 3 post-its  */
    printf("knn: memory per process ~ %.1f MB (Q %.1f, 2 buffers %.1f, G %.1f, k-best %.1f)\n",
           (8.0 * (m * d + 2 * mmax * d + m + mmax + gc * BS) + kb) / 1e6,
           8.0 * m * d / 1e6, 16.0 * mmax * d / 1e6, 8.0 * gc * BS / 1e6, kb / 1e6);
    fflush(stdout);
  }

  /* ---- the ring: timed from here ---- */
  MPI_Barrier(MPI_COMM_WORLD);
  double t0 = MPI_Wtime(), t_comp = 0, t_wait = 0, t_red = 0, tt;

  if (part == 1) knn_init(bd, bi, m, K);
  else if (part == 2) rec_init(rec, n, K);
  else { rec_init(myrec, m, K); rec_init(Dcur, mmax, K); }
  MPI_Request rreq[2] = { MPI_REQUEST_NULL, MPI_REQUEST_NULL };   /* Ain, Dsend */
  sq_norms(Q, m, d, nq);

  int right = (rank + 1) % p, left = (rank - 1 + p) % p;
  const double *cur = Q;                 /* round 0: my own points */
  double *nxt = bufA, *spare = bufB;

  /* Part 1: rounds 0 .. p-1.  Part 2: rounds 0 .. p/2 (block pairs once);
   * for even p, round p/2 is a half round: the pair {i, i+p/2} is the
   * same seen from both ends, so only ranks < p/2 compute it.           */
  int rlast = part == 1 ? p - 1 : p / 2;           /* same for parts 2 and 3 */
  for (int r = 0; r <= rlast; r++) {
    int owner = (rank - r + p) % p;                   /* whose block is cur */
    int64_t first_c = first_of(n, owner), m_c = size_of(n, owner);
    MPI_Request req[2];
    int comm = r < rlast && mode != COMP;             /* last round: no messages */
    int work = !(part >= 2 && p % 2 == 0 && r == p / 2 && rank >= p / 2);

    if (comm) {
      int from = (rank - r - 1 + p) % p;              /* whose block arrives */
      MPI_Irecv(nxt, (int)(size_of(n, from) * d), MPI_DOUBLE, left, r,
                MPI_COMM_WORLD, &req[0]);
      MPI_Isend(cur, (int)(m_c * d), MPI_DOUBLE, right, r, MPI_COMM_WORLD, &req[1]);
    }

    if (mode != COMM && work) {                       /* the messages move meanwhile */
      tt = MPI_Wtime();
      if (mode == COMP && m_c > m) m_c = m;           /* timing only: Q against Q */
      sq_norms(cur, m_c, d, nc);
      if (part == 1)
        update_knn(Q, nq, m, first, cur, nc, m_c, first_c, d, K, G, BS, CB, bd, bi);
      else if (part == 2)
        update_knn_sym(Q, nq, m, first, cur, nc, m_c, first_c, d, K, G, BS, CB, r == 0,
                       rec + first * 2 * K, rec + first_c * 2 * K);
      else                                            /* own -> myrec, visitors -> Dcur */
        update_knn_sym(Q, nq, m, first, cur, nc, m_c, first_c, d, K, G, BS, CB, r == 0,
                       myrec, Dcur);
      t_comp += MPI_Wtime() - tt;
    }

    if (comm) {
      tt = MPI_Wtime();
      MPI_Status st[2];
      MPI_Waitall(2, req, st);                        /* time NOT hidden */
      t_wait += MPI_Wtime() - tt;
      const double *old = cur;                        /* swap roles: */
      cur = nxt;                                      /* the new block       */
      nxt = (old == Q) ? spare : (double *)old;       /* the free buffer     */
    }

    /* Part 3: the post-its of the block I held this round */
    if (part == 3 && r >= 1 && mode != COMP) {
      tt = MPI_Wtime();
      if (r >= 2) {                                   /* its older post-its */
        MPI_Wait(&rreq[0], MPI_STATUS_IGNORE);
        rec_merge(Ain, Dcur, m_c, K);
      }
      MPI_Wait(&rreq[1], MPI_STATUS_IGNORE);          /* Dsend free again */
      t_wait += MPI_Wtime() - tt;
      if (r < rlast) {                                /* on to the right */
        double *t = Dsend; Dsend = Dcur; Dcur = t;
        MPI_Isend(Dsend, (int)m_c, rectype, right, 1000 + r, MPI_COMM_WORLD, &rreq[1]);
        int nowner = (rank - r - 1 + p) % p;          /* next round's block */
        MPI_Irecv(Ain, (int)size_of(n, nowner), rectype, left, 1000 + r,
                  MPI_COMM_WORLD, &rreq[0]);
        rec_init(Dcur, mmax, K);
      } else {                                        /* last round: go home */
        tt = MPI_Wtime();
        MPI_Request h[2];
        MPI_Irecv(Ain, (int)m, rectype, (rank + rlast) % p, 2000, MPI_COMM_WORLD, &h[0]);
        MPI_Isend(Dcur, (int)m_c, rectype, owner, 2000, MPI_COMM_WORLD, &h[1]);
        MPI_Status hs[2];
        MPI_Waitall(2, h, hs);
        rec_merge(Ain, myrec, m, K);                  /* mine + what the others found */
        t_red += MPI_Wtime() - tt;
      }
    }
  }
  if (part == 1) knn_finalize(bd, bi, m, K);
  else if (part == 3) rec_finalize(myrec, m, K, bd, bi);
  else {
    /* merge the partial answers; each process gets those of its own points */
    tt = MPI_Wtime();
    MPI_Reduce_scatter(rec, myrec, rcnt, rectype, mergeop, MPI_COMM_WORLD);
    t_red = MPI_Wtime() - tt;
    rec_finalize(myrec, m, K, bd, bi);
  }
  double t_local = MPI_Wtime() - t0;

  /* ---- times: the slowest process sets the total ---- */
  double mine[4] = { t_local, t_comp, t_wait, t_red }, mx[4], sum[4];
  MPI_Reduce(mine, mx,  4, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
  MPI_Reduce(mine, sum, 4, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
  if (rank == 0) {
    const char *job = getenv("SLURM_JOB_ID"), *step = getenv("SLURM_STEP_ID");
    const char *dname = strrchr(data, '/') ? strrchr(data, '/') + 1 : data;
    printf("knn: total %.3f s   compute max %.3f avg %.3f   wait max %.3f avg %.3f"
           "   reduce/return max %.3f\n", mx[0], mx[1], sum[1] / p, mx[2], sum[2] / p, mx[3]);
    /* times.csv: job,step,data,part,p,thread,total, then extra columns */
    /* extra columns: mode, compute max, wait max, reduce (part 2) or return (part 3) max,
     * tile size BS, number of points n */
    /* correctness runs (-v) are marked TEST, so they never get into times.csv */
    printf("%s,%s,%s,%s,%d,%d,%d,%.3f,%s,%.3f,%.3f,%.3f,%lld,%lld\n",
           verify ? "TEST" : "CSV", job ? job : "-",
           step ? step : "-", dname, part, p, thread, mx[0], mstr, mx[1], mx[2], mx[3],
           (long long)BS, (long long)n);
    fflush(stdout);
  }

  /* ---- gather the answers on process 0 and write; not timed ---- */
  int want_out = mode == BOTH && !(out && !strcmp(out, "none"));
  if (want_out || verify) {
    int *cnt = NULL, *dsp = NULL;
    double *all_d = NULL; int64_t *all_i = NULL;
    if (n * K > INT_MAX) die("n*k too large for one gather");
    if (rank == 0) {
      cnt = malloc(sizeof(int) * p); dsp = malloc(sizeof(int) * p);
      for (int r = 0; r < p; r++) { cnt[r] = (int)(size_of(n, r) * K); dsp[r] = (int)(first_of(n, r) * K); }
      all_d = malloc(sizeof(double) * n * K);
      all_i = malloc(sizeof(int64_t) * n * K);
      if (!all_d || !all_i) die("out of memory on process 0 for the output");
    }
    MPI_Gatherv(bd, (int)(m * K), MPI_DOUBLE, all_d, cnt, dsp, MPI_DOUBLE, 0, MPI_COMM_WORLD);
    MPI_Gatherv(bi, (int)(m * K), MPI_INT64_T, all_i, cnt, dsp, MPI_INT64_T, 0, MPI_COMM_WORLD);

    if (rank == 0 && want_out) {
      char fname[1024];
      if (out) snprintf(fname, sizeof fname, "%s", out);
      else {
        const char *scr = getenv("SCRATCH");
        const char *dname = strrchr(data, '/') ? strrchr(data, '/') + 1 : data;
        snprintf(fname, sizeof fname, "%s/knn-%.*s.mat", scr ? scr : ".",
                 (int)(strstr(dname, ".mat") ? strstr(dname, ".mat") - dname : (long)strlen(dname)), dname);
      }
      if (write_knn(fname, n, K, all_i, all_d)) fprintf(stderr, "knn: cannot write %s\n", fname);
      else printf("knn: wrote %s\n", fname);
    }

    if (rank == 0 && verify) {                         /* serial answer, compare */
      if (n > 50000) printf("knn: verify skipped, n too large for one process\n");
      else {
        int64_t nn, dd, ff, mm; double *X;
        if (personal) X = personal_share(aem, n, d, 0, n);
        else if (read_share(path, 0, 1, &nn, &dd, &ff, &mm, &X)) die("verify: cannot read");
        double *nx = malloc(sizeof(double) * n), *Gs = malloc(sizeof(double) * n * 512);
        double *rd = malloc(sizeof(double) * n * K); int64_t *ri = malloc(sizeof(int64_t) * n * K);
        sq_norms(X, n, d, nx);
        knn_init(rd, ri, n, K);
        update_knn(X, nx, n, 0, X, nx, n, 0, d, K, Gs, 512, 0, rd, ri);
        knn_finalize(rd, ri, n, K);
        double maxn = 0, maxe = 0;
        for (int64_t i = 0; i < n; i++) if (nx[i] > maxn) maxn = nx[i];
        int64_t bad = 0;
        double maxi = 0;
        for (int64_t i = 0; i < n * K; i++) {
          double e = fabs(all_d[i] * all_d[i] - rd[i] * rd[i]);
          if (e > maxe) maxe = e;
          int64_t j = all_i[i], q = i / K;
          if (j < 0 || j >= n || j == q) { bad++; continue; }
          /* the index must be right too: the true distance from q to j,
           * by the plain formula, must equal the distance reported for it */
          double s = 0;
          for (int64_t t = 0; t < d; t++) { double u = X[q * d + t] - X[j * d + t]; s += u * u; }
          e = fabs(s - all_d[i] * all_d[i]);
          if (e > maxi) maxi = e;
        }
        double tol = 4.0 * d * 1.2e-16 * maxn;
        printf("knn: verify against serial: max |d2 - d2_serial| = %.3g, "
               "max |d2 - true d2 of idx| = %.3g (tol %.3g), bad idx %lld: %s\n",
               maxe, maxi, tol, (long long)bad,
               (maxe <= tol && maxi <= tol && !bad) ? "PASS" : "FAIL");
        free(X); free(nx); free(Gs); free(rd); free(ri);
      }
    }
    free(cnt); free(dsp); free(all_d); free(all_i);
  }

  if (part == 2) { MPI_Op_free(&mergeop); free(rec); free(rcnt); }
  if (part >= 2) { MPI_Type_free(&rectype); free(myrec); }
  if (part == 3) { free(Dcur); free(Dsend); free(Ain); }
  free(Q); free(bufA); free(bufB); free(nq); free(nc); free(G); free(bd); free(bi);
  MPI_Finalize();
  return 0;
}
