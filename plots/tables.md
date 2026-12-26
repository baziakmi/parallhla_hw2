# Tables (from times.csv, 31 runs; medians when a case ran more than once)

## Time per data set and part (64 processes x 2 cores, thread on)

| data | Part 1 (s) | Part 2 (s) | Part 3 (s) | P1/P2 | P1/P3 | FAISS, 128 proc. (s) |
|---|---|---|---|---|---|---|
| mnist | 4.58 | 2.52 | 2.50 | 1.82 | 1.83 | 1.9 |
| sift1m | 285.67 | 149.94 | 149.78 | 1.91 | 1.91 | 171.0 |
| personal | 83.19 | 43.85 | 43.86 | 1.90 | 1.90 | – |

## Personal data set as p grows (2 cores per process, thread on)

| p | Part 1 (s) | Part 2 (s) | Part 3 (s) | speedup P1 vs p=8 | efficiency P1 |
|---|---|---|---|---|---|
| 8 | 385.84 | 251.12 | 251.08 | 1.00 | 1.00 |
| 16 | 214.09 | 128.85 | 129.93 | 1.80 | 0.90 |
| 32 | 115.28 | 67.16 | 68.59 | 3.35 | 0.84 |
| 64 | 83.19 | 43.85 | 43.86 | 4.64 | 0.58 |

## Part 1, personal: how much communication is hidden

T_comp: computation only; T_comm: communication only; T_both: the real run.
hidden = (T_comp + T_comm - T_both) / T_comm;  hidden (wait) = 1 - (time in MPI_Waitall of the real run) / T_comm.

| configuration | T_comp (s) | T_comm (s) | T_both (s) | wait in T_both (s) | hidden | hidden (wait) |
|---|---|---|---|---|---|---|
| 64 x 2, thread on | 82.62 | 0.98 | 83.19 | 2.15 | 43% | -119% |
| 64 x 2, thread off | 82.62 | 0.97 | 82.01 | 10.79 | 163% | -1011% |
| 128 x 1, no thread | 82.53 | 1.74 | 83.94 | 60.98 | 19% | -3396% |

## Part 3, personal, 64 x 2: the same run repeated

| runs | mean (s) | std (s) | min (s) | max (s) | (max-min)/min |
|---|---|---|---|---|---|
| 5 | 43.85 | 0.11 | 43.71 | 44.01 | 1% |

## Memory per process (MaxRSS from sacct, MB)

| data | p | Part 1 | Part 2 | Part 3 |
|---|---|---|---|---|
| mnist | 64 | 3 | 3 | 3 |
| sift1m | 64 | 148 | 300 | 155 |
| personal | 8 | 390 | 462 | 420 |
| personal | 16 | 210 | 286 | 224 |
| personal | 32 | 122 | 199 | 128 |
| personal | 64 | 78 | 157 | 82 |
| personal | 128 | 60 | – | – |

Note: sacct samples memory every few seconds; very short steps can show too little.

