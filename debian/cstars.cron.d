# /etc/cron.d/cstars - Software Heritage + upstream origin checkers
SHELL=/bin/sh
PATH=/usr/local/sbin:/usr/local/bin:/sbin:/bin:/usr/sbin:/usr/bin

0 * * * * cstars flock -n /var/lock/cstars-swh.lock -c 'cd /opt/cstars && ./cstars --swh-check >>/var/log/cstars/swh.log 2>&1'
0 4 * * * cstars flock -n /var/lock/cstars-origin.lock -c 'cd /opt/cstars && ./cstars --origin-check >>/var/log/cstars/origin.log 2>&1'
