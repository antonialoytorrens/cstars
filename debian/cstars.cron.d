# /etc/cron.d/cstars — Software Heritage checker
SHELL=/bin/sh
PATH=/usr/local/sbin:/usr/local/bin:/sbin:/bin:/usr/sbin:/usr/bin

0 * * * * cstars cd /opt/cstars && ./cstars --swh-check >>/var/log/cstars-swh.log 2>&1
