#!/bin/bash -l
#SBATCH --job-name=scale
#SBATCH --partition=rome
#SBATCH --ntasks=8
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:40:00
#SBATCH --output=%x-%j.out
# Personal data set, all 3 parts, at the p given on the command line
# (p = 64 is in j64_personal.sh):
#   cd starter
#   sbatch --ntasks=8  jobs/scale.sh
#   sbatch --ntasks=16 jobs/scale.sh
#   sbatch --ntasks=32 jobs/scale.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST, $SLURM_NTASKS processes"
export MPIR_CVAR_ASYNC_PROGRESS=1

for part in 1 2 3; do
  srun ./knn personal $part -a $AEM -o none
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
