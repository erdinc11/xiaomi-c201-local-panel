#!/bin/sh
case "$1" in
 bound|renew)
  ifconfig wlan0 "$ip" netmask "$subnet" up && touch /tmp/online && echo "C201 URL http://$ip/" >/dev/console
  ;;
 deconfig) rm -f /tmp/online; ifconfig wlan0 0.0.0.0 ;;
esac
