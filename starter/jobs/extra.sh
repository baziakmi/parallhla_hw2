#!/bin/bash -l
#SBATCH --job-name=extra
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:40:00
#SBATCH --output=%x-%j.out
# Two questions the first measurements raised, 64 processes x 2 cores:
#  1. Part 1 does not get faster with 128 processes instead of 64, and the
#     personal data set runs at only ~7 GFLOP/s per process: is the tile of
#     distances G (m_c x BS = 33 MB per process at BS = 512) bound by the
#     memory bandwidth of the node?  Try smaller tiles that fit in the cache.
#  2. Communication is ~1% of the time on the personal set, too little to
#     measure its hiding.  On sift1m it is larger: comp only, comm only, and
#     the real run without the thread (the run with it is in j64_mnist_sift).
#   cd starter && make knn && sbatch jobs/extra.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"

export MPIR_CVAR_ASYNC_PROGRESS=1
for bs in 128 32 8; do
  srun ./knn personal 1 -a $AEM -b $bs -o none
done
srun ./knn sift1m 1 -m comm -o none
srun ./knn sift1m 1 -m comp -o none
export MPIR_CVAR_ASYNC_PROGRESS=0
srun ./knn sift1m 1 -o none
srun ./knn sift1m 1 -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
