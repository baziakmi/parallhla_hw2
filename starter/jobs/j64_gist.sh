#!/bin/bash -l
#SBATCH --job-name=j64_gist
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:40:00
#SBATCH --output=%x-%j.out
# gist1m, Part 3 only, ONCE.  Submit this LAST, only when check.sh passed
# and the other jobs ran fine: it takes several minutes on 128 cores.
#   cd starter && sbatch jobs/j64_gist.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=1

srun ./knn gist1m 3                        # -> $SCRATCH/knn-gist1m.mat

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
