#!/bin/bash
# Niente rete, niente cartella personale: vede solo linux/scaricati
S=$(cd "$(dirname "$0")/.."; pwd); exec bwrap --unshare-all --die-with-parent --ro-bind /usr /usr --symlink usr/bin /bin --symlink usr/lib /lib --symlink usr/lib /lib64 --ro-bind /etc/ld.so.cache /etc/ld.so.cache --proc /proc --dev /dev --tmpfs /tmp --bind "$S" /w --setenv HOME /tmp --chdir /w "$@"
