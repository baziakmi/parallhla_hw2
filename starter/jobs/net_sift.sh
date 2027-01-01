#!/bin/bash -l
#SBATCH --job-name=net_sift
#SBATCH --partition=rome
#SBATCH --nodes=2
#SBATCH --ntasks-per-node=32
#SBATCH --cpus-per-task=2
#SBATCH --mem-per-cpu=1G
#SBATCH --time=00:50:00
#SBATCH --output=%x-%j.out
# sift1m (16 MB blocks, 4x the personal ones), 64 x 2 on TWO nodes, over
# Ethernet, tile BS = 512 (the faster one for sift1m).  The communication
# is largest here, so this is where hiding it matters most.
#   cd starter && sbatch jobs/net_sift.sh
source /mnt/apps/share/pds-data/sw/env.sh
source jobs/config.sh
export UCX_TLS=tcp,sm,self
export UCX_NET_DEVICES=ens10f0np0,bond0   # cn36, cn37, cn45 have bond0, not ens10f0np0 (jobs netcheck)
echo "job $SLURM_JOB_ID on $SLURM_JOB_NODELIST"
S="srun -t 00:09:00"

export MPIR_CVAR_ASYNC_PROGRESS=1                     # ---- progress thread ON
$S ./knn sift1m 1 -o none
$S ./knn sift1m 1 -m comm -o none
$S ./knn sift1m 2 -o none
$S ./knn sift1m 3 -o none

export MPIR_CVAR_ASYNC_PROGRESS=0                     # ---- progress thread OFF
$S ./knn sift1m 1 -o none
$S ./knn sift1m 1 -m comm -o none

sacct -j $SLURM_JOB_ID -o JobID,NTasks,AllocCPUS,Elapsed,MaxRSS,State
