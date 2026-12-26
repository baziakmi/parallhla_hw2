# Tables (from times.csv, 74 runs; medians when a case ran more than once)

Standard runs: tile BS = 16 queries, used for the personal-data figures (scaling, hiding, variability).

## Runs left out (analysis/exclude.csv)

- job 2833853 (6 runs): node cn48 ~1.6x slower during this job: sift1m Part 1 took 285.7 s here, 176 s in three runs on other jobs (2834999 cn32, 2835020 x2); repeated on one node in mnist_sift_1node

## Time per data set and part (64 processes x 2 cores, thread on)

Each data set with the tile size BS that was faster for it (both are in the next table).

| data | Part 1 (s) | Part 2 (s) | Part 3 (s) | P1/P2 | P1/P3 | FAISS, 128 proc. (s) |
|---|---|---|---|---|---|---|
| mnist (BS 512) | 4.56 | 2.50 | 2.47 | 1.83 | 1.85 | 1.9 |
| sift1m (BS 512) | 176.19 | 150.05 | 149.97 | 1.17 | 1.17 | 171.0 |
| personal (BS 16) | 35.29 | 22.35 | 23.20 | 1.58 | 1.52 | – |
| gist1m (BS 512) | – | – | 513.34 | – | – | 381.0 |

## Before and after the cache-sized tile (BS 16) - 2 cores per process, thread on

| data | p | part | first tile, BS 512 (s) | BS 16 (s) | faster by |
|---|---|---|---|---|---|
| mnist | 64 | 1 | 4.56 | 6.74 | 0.68x |
| mnist | 64 | 2 | 2.50 | 3.65 | 0.68x |
| mnist | 64 | 3 | 2.47 | 3.63 | 0.68x |
| sift1m | 64 | 1 | 176.19 | 320.03 | 0.55x |
| sift1m | 64 | 2 | 150.05 | 180.91 | 0.83x |
| sift1m | 64 | 3 | 149.97 | 186.50 | 0.80x |
| personal | 8 | 1 | 385.84 | 350.94 | 1.10x |
| personal | 8 | 2 | 251.12 | 237.24 | 1.06x |
| personal | 8 | 3 | 251.08 | 237.10 | 1.06x |
| personal | 16 | 1 | 214.09 | 198.19 | 1.08x |
| personal | 16 | 2 | 128.85 | 125.15 | 1.03x |
| personal | 16 | 3 | 129.93 | 125.60 | 1.03x |
| personal | 32 | 1 | 115.28 | 94.95 | 1.21x |
| personal | 32 | 2 | 67.16 | 69.92 | 0.96x |
| personal | 32 | 3 | 68.59 | 72.66 | 0.94x |
| personal | 64 | 1 | 83.19 | 35.29 | 2.36x |
| personal | 64 | 2 | 43.85 | 22.35 | 1.96x |
| personal | 64 | 3 | 43.86 | 23.20 | 1.89x |

## Personal data set as p grows (2 cores per process, thread on)

| p | Part 1 (s) | Part 2 (s) | Part 3 (s) | speedup P1 vs p=8 | efficiency P1 |
|---|---|---|---|---|---|
| 8 | 350.94 | 237.24 | 237.10 | 1.00 | 1.00 |
| 16 | 198.19 | 125.15 | 125.60 | 1.77 | 0.89 |
| 32 | 94.95 | 69.92 | 72.66 | 3.70 | 0.92 |
| 64 | 35.29 | 22.35 | 23.20 | 9.94 | 1.24 |

## Part 1: how much communication is hidden

T_comp: computation only (no messages); T_comm: communication only (no computation); T_both: the real run.  hidden = (T_comp + T_comm - T_both) / T_comm.
The wait column is the time in MPI_Wait of the real run (max over processes): it also holds waiting for a slower neighbour, so it is not the transfer time alone.  When T_comm is ~1% of T_both, run-to-run noise is as large as T_comm and the percentage means little.

| data | configuration | T_comp (s) | T_comm (s) | T_both (s) | T_comm / T_both | wait in T_both (s) | hidden |
|---|---|---|---|---|---|---|---|
| personal | 64 x 2, thread on | 34.78 | 0.98 | 35.29 | 2.8% | 0.03 | 48% |
| personal | 64 x 2, thread off | 34.78 | 0.96 | 31.53 | 3.1% | 0.52 | 438% |
| personal | 128 x 1, no thread | 20.06 | 1.44 | 20.68 | 7.0% | 1.04 | 58% |

## Part 3, personal, 64 x 2: the same run repeated

| runs | mean (s) | std (s) | min (s) | max (s) | (max-min)/min |
|---|---|---|---|---|---|
| 5 | 23.22 | 0.08 | 23.16 | 23.35 | 1% |

## Memory per process (MaxRSS from sacct, MB)

| data | p | Part 1 | Part 2 | Part 3 |
|---|---|---|---|---|
| sift1m | 64 | 148 | 269 | 125 |
| personal | 8 | 263 | 334 | 293 |
| personal | 16 | 146 | 222 | 161 |
| personal | 32 | 90 | 167 | 97 |
| personal | 64 | 64 | 157 | 82 |
| personal | 128 | 42 | – | – |
| gist1m | 64 | – | – | 453 |

Note: sacct samples memory every few seconds; very short steps can show too little.

## Tile size BS, Part 1, personal, 64 x 2, thread on

The tile of distances G is m_c x BS doubles per process (m_c = 8192 here). Only runs of the same job (same nodes) are compared.

| job | nodes | BS | G tile (MB) | total (s) | compute (s) | vs BS = 512 |
|---|---|---|---|---|---|---|
| 2834998 | cn43 | 16 | 1.0 | 35.34 | 35.34 | 2.35x |
| 2834998 | cn43 | 64 | 4.2 | 50.02 | 50.02 | 1.66x |
| 2834998 | cn43 | 512 | 33.6 | 83.21 | 83.20 | 1.00x |
| 2834998 | cn43 | 512 | 33.6 | 83.01 | 83.00 | 1.00x |

