#!/bin/bash -l
#SBATCH --job-name=tuned_mnist_sift
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:40:00
#SBATCH --output=%x-%j.out
# As j64_mnist_sift.sh, with the cache-sized tile.  (gist1m is not run
# again: the README asks for it once.)
#   cd starter && sbatch jobs/tuned_mnist_sift.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"
export MPIR_CVAR_ASYNC_PROGRESS=1

for data in mnist sift1m; do
  srun ./knn $data 1 $T -o none
  srun ./knn $data 2 $T -o none
  srun ./knn $data 3 $T                      # -> $SCRATCH/knn-$data.mat
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
