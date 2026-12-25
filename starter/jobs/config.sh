# config.sh -- read by every job script.  Change AEM ONCE, here.
AEM=11125                                   # <-- your AEM
DATA=/mnt/apps/share/pds-data
if [ "$AEM" = 10000 ]; then
  echo "WARNING: AEM is still the placeholder 10000: edit jobs/config.sh" >&2
fi
