#!/bin/bash -l
#SBATCH --job-name=net_4nodes
#SBATCH --partition=rome
#SBATCH --nodes=4
#SBATCH --ntasks-per-node=16
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:15:00
#SBATCH --output=%x-%j.out
# Personal, Part 1, 64 x 2 on FOUR nodes (16 per node): twice as many ring
# links cross the network as on two nodes.  Does the time change?
#   cd starter && sbatch jobs/net_4nodes.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
export UCX_TLS=tcp,sm,self
export UCX_NET_DEVICES=ens10f0np0,bond0   # cn36, cn37, cn45 have bond0, not ens10f0np0 (jobs netcheck)
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
T="-b $BS -c $CB"
S="srun -t 00:04:00"

export MPIR_CVAR_ASYNC_PROGRESS=1
$S ./knn personal 1 -a $AEM $T -o none
$S ./knn personal 1 -a $AEM $T -m comm -o none
export MPIR_CVAR_ASYNC_PROGRESS=0
$S ./knn personal 1 -a $AEM $T -o none
$S ./knn personal 1 -a $AEM $T -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
