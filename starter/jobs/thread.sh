#!/bin/bash -l
#SBATCH --job-name=thread
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:40:00
#SBATCH --output=%x-%j.out
# sift1m, Part 1: progress thread on, off, on -- same job, same node.
# Is the thread itself what made the thread-on run (285.7 s, cn48) so much
# slower than thread off (163.3 s, cn32), or were the nodes different?
#   cd starter && sbatch jobs/thread.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
for th in 1 0 1; do
  export MPIR_CVAR_ASYNC_PROGRESS=$th
  srun ./knn sift1m 1 -o none
done
sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
