#!/bin/bash -l
#SBATCH --job-name=netcheck
#SBATCH --partition=rome
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=8
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:05:00
#SBATCH --output=%x-%j.out
# Which network device works for MPI across nodes?  ens10f0np0 (from the
# course) does not exist on cn36/cn45; UCX offered bond0 instead.
# Small and short: TEST lines only, nothing for times.csv.
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
export UCX_TLS=tcp,sm,self
for dev in bond0 ens10f0np0,bond0; do
  export UCX_NET_DEVICES=$dev
  echo "---- UCX_NET_DEVICES=$dev"
  srun -t 00:01:00 ./knn personal 1 -a $AEM -n 5003 -v -o none 2>&1 | grep -E "verify|Destination|not available" | sort | uniq -c
done
