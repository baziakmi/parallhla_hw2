#!/bin/bash -l
#SBATCH --job-name=test_core
#SBATCH --partition=rome
#SBATCH --ntasks=1
#SBATCH --cpus-per-task=1
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:05:00
#SBATCH --output=%x-%j.out
# Check the serial kernel against a slow brute force, in one process.
#   make test_core && sbatch test_core.sh     then look at test_core-<job>.out
source /mnt/apps/share/pds-data/sw/env.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
srun ./test_core mnist /mnt/apps/share/pds-data/mnist.mat 35   # first 2000 points
srun ./test_core personal 11125 2000                             # put your AEM here
