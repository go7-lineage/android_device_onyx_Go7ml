#!/vendor/bin/sh
d=/metadata/go7ml
mkdir -p $d
dmesg -w > $d/chglog-kmsg.txt 2>&1 &
sleep 3
{
    ls -lZ /dev/dri
    for c in /sys/class/drm/card*; do
        echo "${c##*/} $(readlink $c/device/driver)"
    done
    getprop | grep -e bootmode -e vendor.hwc -e init.svc -e minui -e charger
} > $d/chglog-state.txt 2>&1
i=0
while [ $i -lt 120 ]; do
    {
        echo "== $(cat /proc/uptime)"
        for pid in $(pgrep -f health-service.example); do
            echo "pid $pid wchan $(cat /proc/$pid/wchan)"
            ls -l /proc/$pid/fd | grep dri
        done
        cat /sys/devices/virtual/sepdc/debug/status
    } >> $d/chglog-state.txt 2>&1
    sync
    sleep 5
    i=$((i + 1))
done
