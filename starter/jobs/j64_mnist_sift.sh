#!/bin/bash -l
#SBATCH --job-name=j64_mnist_sift
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:45:00
#SBATCH --output=%x-%j.out
# mnist and sift1m, all 3 parts, 64 processes x 2 cores, thread on.
# Part 3 writes the output to $SCRATCH (keep it there: too large for git).
#   cd starter && sbatch jobs/j64_mnist_sift.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=1

for data in mnist sift1m; do
  srun ./knn $data 1 -o none
  srun ./knn $data 2 -o none
  srun ./knn $data 3                       # -> $SCRATCH/knn-$data.mat
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
