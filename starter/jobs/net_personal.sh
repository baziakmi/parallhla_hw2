#!/bin/bash -l
#SBATCH --job-name=net_personal
#SBATCH --partition=rome
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:30:00
#SBATCH --output=%x-%j.out
# Personal data set, 64 processes x 2 cores on TWO nodes (32 per node), so
# that messages cross the network.  InfiniBand is down on rome (Dec 2026):
# MPI goes over 10 Gb/s Ethernet (the two UCX lines below, from the course).
# Same runs as tuned_personal.sh, minus the repeats.
#   cd starter && sbatch jobs/net_personal.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
export UCX_TLS=tcp,sm,self
export UCX_NET_DEVICES=ens10f0np0,bond0   # cn36, cn37, cn45 have bond0, not ens10f0np0 (jobs netcheck)
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"
S="srun -t 00:05:00"            # a step that hangs is killed after 5 minutes

export MPIR_CVAR_ASYNC_PROGRESS=1                     # ---- progress thread ON
$S ./knn personal 1 -a $AEM $T -o none
$S ./knn personal 1 -a $AEM $T -m comp -o none
$S ./knn personal 1 -a $AEM $T -m comm -o none
$S ./knn personal 2 -a $AEM $T -o none
$S ./knn personal 3 -a $AEM $T -o none
$S ./knn personal 3 -a $AEM $T -m comm -o none

export MPIR_CVAR_ASYNC_PROGRESS=0                     # ---- progress thread OFF
$S ./knn personal 1 -a $AEM $T -o none
$S ./knn personal 1 -a $AEM $T -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
