#!/bin/bash -l
#SBATCH --job-name=check
#SBATCH --partition=rome
#SBATCH --ntasks=8
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:10:00
#SBATCH --output=%x-%j.out
# RUN THIS FIRST.  Correctness only, small and cheap: the serial kernel,
# then all three parts on 8 processes against a serial answer (-v).
# Every result line must say PASS before you submit anything else.
# These runs print TEST lines, not CSV: they do not go into times.csv.
#   cd starter && sbatch jobs/check.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export MPIR_CVAR_ASYNC_PROGRESS=1

srun --ntasks=1 --cpus-per-task=1 ./test_core mnist $DATA/mnist.mat 35
srun --ntasks=1 --cpus-per-task=1 ./test_core personal $AEM 2000
for part in 1 2 3; do
  srun ./knn personal $part -a $AEM -n 5003 -v -o none
done
srun ./knn personal 3 -a $AEM -n 5003 -b 7 -c 113 -v -o none   # odd tiles and chunks
export MPIR_CVAR_ASYNC_PROGRESS=0                       # and once without the thread
srun ./knn personal 3 -a $AEM -n 5003 -v -o none
OUT=$SLURM_JOB_NAME-$SLURM_JOB_ID.out          # count only the result lines
echo "---- result lines: passed / failed (expect 7 / 0)"
grep -E "verify against|^tolerance" $OUT | grep -c PASS
grep -E "verify against|^tolerance" $OUT | grep -c FAIL
