# config.sh -- read by every job script.  Change AEM ONCE, here.
AEM=11125                                   # <-- your AEM
DATA=/mnt/apps/share/pds-data
# Tile of distances for the tuned runs (jobs/tuned_*.sh): BS queries x CB
# candidates = 16 x 8192 doubles = 1 MB per process, the same for every p.
# (jobs/tiles.sh: 1 MB tile 2.4x faster than the 33 MB of the first runs.)
BS=16
CB=8192
if [ "$AEM" = 10000 ]; then
  echo "WARNING: AEM is still the placeholder 10000: edit jobs/config.sh" >&2
fi
