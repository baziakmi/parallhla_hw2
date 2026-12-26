#!/bin/bash -l
#SBATCH --job-name=tuned_scale
#SBATCH --partition=rome
#SBATCH --ntasks=8
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:30:00
#SBATCH --output=%x-%j.out
# As scale.sh, with the cache-sized tile (the same 1 MB for every p):
#   cd starter
#   sbatch --ntasks=8  jobs/tuned_scale.sh
#   sbatch --ntasks=16 jobs/tuned_scale.sh
#   sbatch --ntasks=32 jobs/tuned_scale.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"
export MPIR_CVAR_ASYNC_PROGRESS=1

for part in 1 2 3; do
  srun ./knn personal $part -a $AEM $T -o none
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
