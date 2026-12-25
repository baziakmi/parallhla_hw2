#!/bin/bash -l
#SBATCH --job-name=j128x1
#SBATCH --partition=rome
#SBATCH --ntasks=128
#SBATCH --cpus-per-task=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:20:00
#SBATCH --output=%x-%j.out
# Part 1 on the same 128 cores as 64 x 2, but as 128 processes of 1 core,
# no progress thread (it would have no core of its own).
#   cd starter && sbatch jobs/j128x1.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=0

srun ./knn personal 1 -a $AEM -o none
srun ./knn personal 1 -a $AEM -m comp -o none
srun ./knn personal 1 -a $AEM -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
