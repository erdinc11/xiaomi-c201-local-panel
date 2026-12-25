set +x
umask 077
export PATH=/bin:/sbin:/usr/bin:/usr/sbin:/mnt/usr/bin:/mnt/data/bin
export LD_LIBRARY_PATH=/mnt/usr/lib:/mnt/data/lib
echo "C201 LOCAL START"
for name in S00init S01update_mac S01zram S09sstar_ko S09wifi_ko S40network; do
 /mnt/usr/etc/init.d/$name start
done
mkdir -p /var/run/wpa_supplicant
/mnt/usr/bin/wifi_driver.sh LOAD_WIFI
/mnt/usr/bin/wifi_driver.sh SET_CC
ifconfig wlan0 up
sleep 1
/bin/c201web &
/bin/c201net &
