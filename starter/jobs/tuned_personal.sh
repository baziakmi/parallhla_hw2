#!/bin/bash -l
#SBATCH --job-name=tuned_personal
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:30:00
#SBATCH --output=%x-%j.out
# As j64_personal.sh, with the cache-sized tile (BS x CB from config.sh).
# One node, as the first runs (cn48), and because a 3-node job failed in
# MPI_Init (UCX, job 2834959).
#   cd starter && sbatch jobs/tuned_personal.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"

export MPIR_CVAR_ASYNC_PROGRESS=1                     # ---- progress thread ON
srun ./knn personal 1 -a $AEM $T -o none
srun ./knn personal 1 -a $AEM $T -m comp -o none
srun ./knn personal 1 -a $AEM $T -m comm -o none
srun ./knn personal 2 -a $AEM $T -o none
srun ./knn personal 3 -a $AEM $T -o $SCRATCH/knn-personal.mat   # the file to commit
for i in 2 3 4 5; do
  srun ./knn personal 3 -a $AEM $T -o none                       # 5 runs of Part 3 in all
done
srun ./knn personal 3 -a $AEM $T -m comp -o none
srun ./knn personal 3 -a $AEM $T -m comm -o none

export MPIR_CVAR_ASYNC_PROGRESS=0                     # ---- progress thread OFF
srun ./knn personal 1 -a $AEM $T -o none
srun ./knn personal 1 -a $AEM $T -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
