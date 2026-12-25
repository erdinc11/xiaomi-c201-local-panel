#!/bin/sh
umask 077
ctrl=/var/run/wpa_supplicant
D=/mnt/data/c201
W="wpa_supplicant -Dnl80211 -iwlan0"
cli(){ wpa_cli -p "$ctrl" -i wlan0 "$@"; }
stop_wifi(){
killall udhcpd udhcpc wpa_supplicant 2>/dev/null
sleep 1
rm -f "$ctrl/wlan0" /tmp/client /tmp/online
ifconfig wlan0 down
ifconfig wlan0 0.0.0.0 up
}
station(){
if [ -s /tmp/trial ];then cp /tmp/trial /tmp/sta.conf
elif [ -e $D.reset ];then
echo "ctrl_interface=$ctrl">/tmp/sta.conf
$W -c/tmp/sta.conf -B
return 1
elif [ -s $D.net ];then cp $D.net /tmp/sta.conf
else
ssid=$(config get nvm wifi_ssid)
pass=$(config get nvm wifi_pwd)
if [ -z "$ssid" ]; then
ssid=$(config get nvm bind wifi_ssid)
pass=$(config get nvm bind wifi_pwd)
fi
{
echo "ctrl_interface=$ctrl"
if [ -n "$ssid" ]; then
echo 'network={'
printf ' ssid="%s"\n' "$ssid"
if [ -n "$pass" ];then printf ' psk="%s"\n' "$pass";else echo ' key_mgmt=NONE';fi
echo ' scan_ssid=1'
echo '}'
fi
} >/tmp/sta.conf
unset pass ssid
fi
$W -c/tmp/sta.conf -B || return 1
udhcpc -i wlan0 -x hostname:c201 -s /etc/c201-dhcp -b &
i=0
while [ "$i" -lt 25 ]; do
if [ -f /tmp/online ]; then
if [ -s /tmp/trial ]; then
if cp /tmp/trial $D.new && mv $D.new $D.net;then sync;else echo SAVEERR; return 1;fi
fi
rm -f /tmp/trial /tmp/badwifi /tmp/setup /tmp/mute $D.reset
echo 'C201 ONLINE'
while [ "$i" -lt 40 ];do
sleep 3
if cli status | grep -q '^wpa_state=COMPLETED';then i=0;else i=$((i+3));fi
done
return 1
fi
sleep 1
i=$((i+1))
done
}
while :; do
station
if [ -s /tmp/trial ];then touch /tmp/badwifi;rm -f /tmp/trial;fi
cli scan >/dev/null
sleep 4
cli scan_results >/tmp/networks
stop_wifi
touch /tmp/setup
ifconfig wlan0 192.168.1.1 netmask 255.255.255.0 up
if ! $W -c/etc/c201-ap -B; then
echo "C201 AP ERROR"; sleep 4; stop_wifi;continue
fi
touch /tmp/leases
udhcpd /etc/c201-pool
echo "C201 SETUP 192.168.1.1"
while [ ! -s /tmp/trial ];do
if cli list_sta | grep -q '^[0-9a-fA-F][0-9a-fA-F]:';then touch /tmp/client;else rm -f /tmp/client;fi
sleep 1
done
sleep 1
stop_wifi
done
#                                                                                                         
