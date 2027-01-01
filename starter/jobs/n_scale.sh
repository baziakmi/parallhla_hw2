#!/bin/bash -l
#SBATCH --job-name=n_scale
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:30:00
#SBATCH --output=%x-%j.out
# How Parts 2 and 3 change as n grows: the personal data set with its first
# n = 2^16 ... 2^20 points, 64 x 2 on one node, tile BS x CB from config.sh.
# Computation grows like n^2, the Part 2 reduction (and its memory) like n,
# the Part 3 return like n/p.  Part 1 as the reference.
#   cd starter && make knn && sbatch jobs/n_scale.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=1
T="-b $BS -c $CB"
S="srun -t 00:06:00"

for n in 65536 131072 262144 524288 1048576; do
  for part in 1 2 3; do
    $S ./knn personal $part -a $AEM -n $n $T -o none
  done
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
