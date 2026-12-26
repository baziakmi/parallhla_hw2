#!/bin/bash -l
#SBATCH --job-name=tuned_128x1
#SBATCH --partition=rome
#SBATCH --ntasks=128
#SBATCH --cpus-per-task=1
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:20:00
#SBATCH --output=%x-%j.out
# As j128x1.sh, with the cache-sized tile: now that the memory bandwidth is
# not the limit, do 128 computing processes beat 64 + 64 progress threads?
#   cd starter && sbatch jobs/tuned_128x1.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"
export MPIR_CVAR_ASYNC_PROGRESS=0

srun ./knn personal 1 -a $AEM $T -o none
srun ./knn personal 1 -a $AEM $T -m comp -o none
srun ./knn personal 1 -a $AEM $T -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
