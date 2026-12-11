#!/system/bin/sh
# G3 boot service (init service "g3boot", /system/etc/init/g3boot.rc, runs once when the DJI UI starts (dji.glasses_service=1; this firmware never sets sys.boot_completed)).
# Runs every script in /data/local/tmp/g3/boot.d/ in name order, each detached.
# Any app that must survive a restart adds a script there. Log: /data/local/tmp/g3/boot.log
G3=/data/local/tmp/g3
mkdir -p $G3
LOG=$G3/boot.log
[ -f $LOG ] && [ $(wc -c < $LOG) -gt 65536 ] && : > $LOG
echo "$(date '+%F %T') boot: start" >> $LOG
for s in $G3/boot.d/*.sh; do
  [ -f "$s" ] || continue
  echo "$(date '+%F %T') boot: $s" >> $LOG
  setsid sh "$s" </dev/null >> $LOG 2>&1 &
done
echo "$(date '+%F %T') boot: done" >> $LOG
