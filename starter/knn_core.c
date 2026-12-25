#include <math.h>   //INFINITY, sqrt
#include <cblas.h>  //cblas_dgemm
#include "knn_core.h"

//gemisma apostasewn kai deiktwn me kena
void knn_init(double *bd, int64_t *bi, int64_t m, int k) {
    for (int64_t i = 0; i < m * k; i++) { bd[i] = INFINITY; bi[i] = -1; }
}

//upologismos tetragwnou pinaka
void sq_norms(const double *X, int64_t m, int64_t d, double *nrm) {
    for (int64_t i = 0; i < m; i++) {
        //deikths sthn arxhkh thesh
        const double *x = X + i * d;
        //athroisma
        double s = 0;
    for (int64_t j = 0; j < d; j++) s += x[j] * x[j];
    nrm[i] = s;
  }
}

//antikatastash heap (dentrou opou kathe arithmos einai megaluteros h isos apo tous duo apo katw tou)
//panta oti kainourgio erxetai to sugrinoume me to xeirotero dld to kefali dentrou
static void sift_down(double *bd, int64_t *bi, int k) {
    //torinh thesh
    int x = 0;
    //epanalambanoume mexri return
    for (;;) {
        //thesh aristerou, deksiou paidiou kai megaluterou
        int l = 2 * x + 1, r = l + 1, big = x;
        //an uparxei aristero/deksi paidi kai megalutero 
        if (l < k && bd[l] > bd[big]) big = l;
        if (r < k && bd[r] > bd[big]) big = r;
        //an to big den allakse kanena paidi de einai megalutero
        if (big == x) return;      
        //antalagh timwn              
        double td = bd[x]; bd[x] = bd[big]; bd[big] = td;   
        int64_t ti = bi[x]; bi[x] = bi[big]; bi[big] = ti;  
        x = big;
    }
}

//update listwn shmeiwn
void update_knn(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                const double *C, const double *nc, int64_t m_c, int64_t first_c,
                int64_t d, int k, double *G, int64_t BS,
                double *bd, int64_t *bi) {

    //xwrismos se omades 512 shmeiwn
    for (int64_t t = 0; t < m_q; t += BS) {
        //an mikrotero apo 512 pernw osa einai
        int64_t bs = (m_q - t < BS) ? m_q - t : BS;

    //upologismos me cbla -2*(q*c), grapse pinaka G
    //Q + t*d kathe shmeio pianei d theseis ara t arxizei shmeio t*d
    cblas_dgemm(CblasColMajor, CblasTrans, CblasNoTrans,
                (int)m_c, (int)bs, (int)d,
                -2.0, C, (int)d,
                      Q + t * d, (int)d,
                 0.0, G, (int)m_c);

        for (int64_t a = 0; a < bs; a++) {
            //poio einai sta dika m shmeia
            int64_t local  = t + a;
            //poio einai se ola ta shmeia
            int64_t global = first_q + local;
            double  *bdl = bd + local * k;
            int64_t *bil = bi + local * k;
            //−2(q·c)
            const double *g = G + a * m_c;
            //Q^2
            double nql = nq[local];

            for (int64_t b = 0; b < m_c; b++) {
                int64_t jglobal = first_c + b;
                if (jglobal == global) continue;        
                double d2 = nql + nc[b] + g[b];
                if (d2 < 0) d2 = 0;                     
                if (d2 < bdl[0]) {                      
                    bdl[0] = d2; bil[0] = jglobal;
                    //briskw poios einai o xeiroteros kai ton fernw prwth thesh
                    sift_down(bdl, bil, k);
                }
            }
        }
    }
}

//bale to heap se seira kai kane sqrt
void knn_finalize(double *bd, int64_t *bi, int64_t m, int k) {
    //gia kathe shmeio pare to xartaki tou
    for (int64_t i = 0; i < m; i++) {
        double  *d = bd + i * k;
        int64_t *x = bi + i * k;
        //bale tous se seira
        for (int r = 1; r < k; r++) {              
            double dv = d[r]; 
            int64_t xv = x[r];
            int s = r - 1;
            //insertion sort
            while (s >= 0 && d[s] > dv) { d[s + 1] = d[s]; x[s + 1] = x[s]; s--; }
            d[s + 1] = dv; x[s + 1] = xv;
        }
    //riza
    for (int r = 0; r < k; r++) d[r] = sqrt(d[r]);                                   
    }
}



/* ---- Part 2 ---- */
 
//idio me sift_down aplws me enan pinaka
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

//idio me update_knn
static inline void rec_offer(double *rec, int k, double d2, double j) {
    if (d2 < rec[0]) { rec[0] = d2; rec[k] = j; sift_down_rec(rec, rec + k, k); }
}

//idio me knn_init
void rec_init(double *rec, int64_t m, int k) {
    for (int64_t i = 0; i < m; i++)
        for (int r = 0; r < k; r++) { rec[i * 2 * k + r] = INFINITY; rec[i * 2 * k + k + r] = -1; }
}

void update_knn_sym(const double *Q, const double *nq, int64_t m_q, int64_t first_q,
                    const double *C, const double *nc, int64_t m_c, int64_t first_c,
                    int64_t d, int k, double *G, int64_t BS, int self,
                    double *rec_q, double *rec_c) {

    for (int64_t t = 0; t < m_q; t += BS) {
        int64_t bs = (m_q - t < BS) ? m_q - t : BS;

        cblas_dgemm(CblasColMajor, CblasTrans, CblasNoTrans,
                (int)m_c, (int)bs, (int)d,
                -2.0, C, (int)d,
                      Q + t * d, (int)d,
                 0.0, G, (int)m_c);

        for (int64_t a = 0; a < bs; a++) {
            int64_t local = t + a, global = first_q + local;
            double *rq = rec_q + local * 2 * k;
            const double *g = G + a * m_c;
            double nql = nq[local];
            for (int64_t b = 0; b < m_c; b++) {
                int64_t jglobal = first_c + b;
                if (jglobal == global) continue;
                double d2 = nql + nc[b] + g[b];
                if (d2 < 0) d2 = 0;
                //grapse sto diko mou xarti auton p hrthe an aksizei
                rec_offer(rq, k, d2, (double)jglobal);   
                //grapse kai sto diko s xarti emena an aksizei           
                if (!self) rec_offer(rec_c + b * 2 * k, k, d2, (double)global);
            }
        }
    }
}

//enwse duo diergasies
void rec_merge(const double *in, double *inout, int64_t m, int k) {
    for (int64_t i = 0; i < m; i++) {
        const double *a = in + i * 2 * k;
        double *b = inout + i * 2 * k;
        for (int r = 0; r < k; r++) rec_offer(b, k, a[r], a[k + r]);
    }
}

//ksexwrise tis apostaseis kai ta onomata
void rec_finalize(const double *rec, int64_t m, int k, double *bd, int64_t *bi) {
    for (int64_t i = 0; i < m; i++)
        for (int r = 0; r < k; r++) {
          bd[i * k + r] = rec[i * 2 * k + r];
          bi[i * k + r] = (int64_t)rec[i * 2 * k + k + r];
        }
    knn_finalize(bd, bi, m, k);               
}
