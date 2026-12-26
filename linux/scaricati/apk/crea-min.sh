#!/bin/bash
# rootfs Alpine aarch64 per il proiettore: apk statico, solo pacchetti firmati, sandbox con rete ma senza cartella personale
cd "$(dirname "$0")"; S=$(cd ..;pwd)
exec bwrap --unshare-all --share-net --die-with-parent --uid 0 --gid 0 --ro-bind /etc/resolv.conf /etc/resolv.conf --ro-bind /etc/ssl /etc/ssl --ro-bind /etc/ca-certificates /etc/ca-certificates --proc /proc --dev /dev --tmpfs /tmp --bind "$S" /w --chdir /w/apk /w/apk/st/sbin/apk.static --root /w/apk/root-min --arch aarch64 --initdb --no-scripts --keys-dir /w/apk/mini/etc/apk/keys -X https://dl-cdn.alpinelinux.org/alpine/v3.25/main -X https://dl-cdn.alpinelinux.org/alpine/v3.25/community --cache-dir /w/apk/cache "$@"
