#!/bin/bash -l
#SBATCH --job-name=tiles
#SBATCH --partition=rome
#SBATCH --ntasks=64
#SBATCH --cpus-per-task=2
#SBATCH --nodes=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:25:00
#SBATCH --output=%x-%j.out
# A FAIR comparison of tile sizes: all of them, the standard 512 included,
# in the same job, so on the same nodes with the same neighbours.
# (extra.sh ran BS = 128, 32, 8 on 3 nodes; its BS = 512 reference,
# j64_personal, ran on 1 node: not comparable.)
#   cd starter && sbatch jobs/tiles.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=1

for bs in 512 64 16 512; do                 # 512 twice: first and last, to see drift
  srun ./knn personal 1 -a $AEM -b $bs -o none
done

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
