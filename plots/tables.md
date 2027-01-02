# Tables (from times.csv, 80 runs; medians when a case ran more than once)

Standard runs: tile BS = 16 queries, used for the personal-data figures (scaling, hiding, variability).

## Time per data set and part (64 processes x 2 cores, thread on)

Each data set with the tile size BS that was faster for it (both are in the next table); the three parts of a row come from the same job.

| data | job | Part 1 (s) | Part 2 (s) | Part 3 (s) | P1/P2 | P1/P3 | FAISS, 128 proc. (s) |
|---|---|---|---|---|---|---|---|
| mnist (BS 512) | 2835106 | 4.56 | 2.50 | 2.47 | 1.83 | 1.85 | 1.9 |
| sift1m (BS 512) | 2835106 | 285.75 | 150.05 | 149.97 | 1.90 | 1.91 | 171.0 |
| personal (BS 16) | 2835025 | 35.23 | 22.35 | 23.20 | 1.58 | 1.52 | – |
| gist1m (BS 512) | 2834817 | – | – | 513.34 | – | – | 381.0 |

## Before and after the cache-sized tile (BS 16) - 2 cores per process, thread on

| data | p | part | first tile, BS 512 (s) | BS 16 (s) | faster by |
|---|---|---|---|---|---|
| mnist | 64 | 1 | 4.56 | 6.74 | 0.68x |
| mnist | 64 | 2 | 2.50 | 3.65 | 0.68x |
| mnist | 64 | 3 | 2.47 | 3.63 | 0.68x |
| sift1m | 64 | 1 | 285.75 | 320.03 | 0.89x |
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
| personal | 64 | 1 | 83.19 | 35.23 | 2.36x |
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

## Memory per process (MaxRSS from sacct, MB), tile BS = 512

| data | p | Part 1 | Part 2 | Part 3 |
|---|---|---|---|---|
| sift1m | 64 | 148 | 300 | 155 |
| personal | 8 | 390 | 462 | 420 |
| personal | 16 | 210 | 286 | 224 |
| personal | 32 | 122 | 199 | 128 |
| personal | 64 | 78 | 157 | 82 |
| personal | 128 | 60 | – | – |
| gist1m | 64 | – | – | 453 |

Note: sacct samples memory every few seconds; very short steps can show too little.

## One node against the network (2+ nodes, MPI over 10 Gb/s Ethernet)

Same data, part, p, cores per process, thread and tile; medians over runs.  wait = time in MPI_Wait (max over processes).

| data | part | p x cores | thread | BS | mode | 1 node (s) | wait | nodes | network (s) | wait | network / 1 node |
|---|---|---|---|---|---|---|---|---|---|---|---|
| sift1m | 1 | 64 x 2 | off | 512 | both | 163.20 | 3.47 | 2 | 281.74 | 134.37 | 1.73x |
| sift1m | 1 | 64 x 2 | off | 512 | comm | 2.85 | 2.83 | 2 | 2.43 | 2.42 | 0.86x |
| sift1m | 1 | 64 x 2 | on | 512 | both | 230.93 | 10.90 | 2 | 284.26 | 120.90 | 1.23x |
| sift1m | 1 | 64 x 2 | on | 512 | comm | 2.88 | 2.87 | 2 | 2.46 | 2.45 | 0.85x |
| sift1m | 2 | 64 x 2 | on | 512 | both | 150.00 | 6.63 | 2 | 150.62 | 53.91 | 1.00x |
| sift1m | 3 | 64 x 2 | on | 512 | both | 149.88 | 9.94 | 2 | 150.60 | 55.97 | 1.00x |
| personal | 1 | 64 x 2 | off | 16 | both | 31.53 | 0.52 | 2 | 33.70 | 5.09 | 1.07x |
| personal | 1 | 64 x 2 | off | 16 | both | 31.53 | 0.52 | 4 | 45.62 | 16.89 | 1.45x |
| personal | 1 | 64 x 2 | off | 16 | comm | 0.96 | 0.96 | 2 | 0.61 | 0.61 | 0.63x |
| personal | 1 | 64 x 2 | off | 16 | comm | 0.96 | 0.96 | 4 | 0.56 | 0.56 | 0.58x |
| personal | 1 | 64 x 2 | on | 16 | both | 35.29 | 0.03 | 2 | 35.58 | 5.07 | 1.01x |
| personal | 1 | 64 x 2 | on | 16 | both | 35.29 | 0.03 | 4 | 47.11 | 16.75 | 1.33x |
| personal | 1 | 64 x 2 | on | 16 | comm | 0.98 | 0.98 | 2 | 0.62 | 0.62 | 0.64x |
| personal | 1 | 64 x 2 | on | 16 | comm | 0.98 | 0.98 | 4 | 0.63 | 0.62 | 0.64x |
| personal | 1 | 64 x 2 | on | 16 | comp | 34.78 | 0.00 | 2 | 35.12 | 0.00 | 1.01x |
| personal | 1 | 128 x 1 | off | 16 | both | 20.68 | 1.04 | 2 | 20.09 | 4.21 | 0.97x |
| personal | 1 | 128 x 1 | off | 16 | comm | 1.44 | 1.44 | 2 | 1.26 | 1.25 | 0.87x |
| personal | 1 | 128 x 1 | off | 16 | comp | 20.06 | 0.00 | 2 | 20.81 | 0.00 | 1.04x |
| personal | 2 | 64 x 2 | on | 16 | both | 22.35 | 0.27 | 2 | 22.09 | 3.17 | 0.99x |
| personal | 3 | 64 x 2 | on | 16 | both | 23.20 | 0.57 | 2 | 23.28 | 4.40 | 1.00x |
| personal | 3 | 64 x 2 | on | 16 | comm | 0.65 | 0.63 | 2 | 0.47 | 0.43 | 0.73x |

## Personal data set as n grows (job 2843128, p = 64, BS = 16)

Computation grows like n^2; the Part 2 reduction (and its k-best of all n points) like n; the Part 3 return like n/p.

| n | Part 1 (s) | Part 2 (s) | Part 3 (s) | P2 reduce (s) | P3 return (s) | reduce / P2 | return / P3 | P3 / P2 |
|---|---|---|---|---|---|---|---|---|
| 65536 | 0.59 | 0.47 | 0.43 | 0.08 | 0.02 | 17.4% | 5.6% | 0.918 |
| 131072 | 2.26 | 1.53 | 1.51 | 0.18 | 0.10 | 11.5% | 6.5% | 0.982 |
| 262144 | 9.02 | 5.79 | 5.67 | 0.60 | 0.26 | 10.4% | 4.5% | 0.981 |
| 524288 | 37.73 | 23.14 | 23.82 | 2.47 | 0.98 | 10.7% | 4.1% | 1.030 |
| 1048576 | 189.81 | 137.66 | 138.42 | 11.47 | 4.43 | 8.3% | 3.2% | 1.006 |

## Tile size BS, Part 1, personal, 64 x 2, thread on

The tile of distances G is m_c x BS doubles per process (m_c = 8192 here). Only runs of the same job (same nodes) are compared.

| job | nodes | BS | G tile (MB) | total (s) | compute (s) | vs BS = 512 |
|---|---|---|---|---|---|---|
| 2834998 | cn43 | 16 | 1.0 | 35.34 | 35.34 | 2.35x |
| 2834998 | cn43 | 64 | 4.2 | 50.02 | 50.02 | 1.66x |
| 2834998 | cn43 | 512 | 33.6 | 83.21 | 83.20 | 1.00x |
| 2834998 | cn43 | 512 | 33.6 | 83.01 | 83.00 | 1.00x |

