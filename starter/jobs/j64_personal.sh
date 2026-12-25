#!/bin/bash -l
#SBATCH --job-name=j64_personal
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:30:00
#SBATCH --output=%x-%j.out
# Personal data set, 64 processes x 2 cores.  One run per srun (= job step).
# Covers: all 3 parts at p = 64; Part 1 compute-only / communication-only /
# both, thread on and off (how much is hidden); Part 3 five times
# (variability); MaxRSS of every step (sacct at the end).
#   cd starter && sbatch jobs/j64_personal.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"

export MPIR_CVAR_ASYNC_PROGRESS=1                     # ---- progress thread ON
srun ./knn personal 1 -a $AEM -o none
srun ./knn personal 1 -a $AEM -m comp -o none
srun ./knn personal 1 -a $AEM -m comm -o none
srun ./knn personal 2 -a $AEM -o none
srun ./knn personal 3 -a $AEM -o $SCRATCH/knn-personal.mat   # the file to commit
for i in 2 3 4 5; do
  srun ./knn personal 3 -a $AEM -o none                      # 5 runs of Part 3 in all
done
srun ./knn personal 3 -a $AEM -m comp -o none
srun ./knn personal 3 -a $AEM -m comm -o none

export MPIR_CVAR_ASYNC_PROGRESS=0                     # ---- progress thread OFF
srun ./knn personal 1 -a $AEM -o none
srun ./knn personal 1 -a $AEM -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
