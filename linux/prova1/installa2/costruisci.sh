#!/bin/bash
# Costruisce la versione installata (normale + soccorso) e il pacchetto per provarla prima in RAM. Solo file locali. Prima serve sorgenti/costruisci.sh
set -e; cd "$(dirname "$0")"; Q=$PWD; S=$Q/sorgenti; PS=$Q/../sorgenti; LX=$Q/../..; C=$Q/../costruzione; M=$LX/scaricati/apk/root-min; A=~/f300-linux/analisi; . $LX/ambiente.sh; mkdir -p costruzione/lav; cd costruzione/lav
# --- programmi cambiati nella seconda versione
FL="-O2 -Wall -Wno-parentheses -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I $C/inc -I $C"; aarch64-linux-gcc $FL -o guardia $S/guardia.c; aarch64-linux-gcc -DTETTO=6 -DLUNGA=4 -DFILO=3000 $FL -o guardia-breve $S/guardia.c; aarch64-linux-strip guardia guardia-breve
(cd $S; PATH=$PATH:$LX/scaricati/tc-musl/bin; V=$LX/scaricati/video/out; aarch64-buildroot-linux-musl-gcc -O3 -mcpu=cortex-a35 -Wall -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation -static -s -o $Q/costruzione/lav/hdmi hdmi.c -I$V/include -I$V/include/libdrm $V/lib/libdrm.a -lpthread -lm)
# --- sistema in RAM
rm -rf r-n r-s; mkdir r-n; (cd $C/r-S; tar c --exclude=./init --exclude=./usb.sh --exclude=./bin/prova .) | tar x -C r-n; cd r-n
mkdir -p dati lib/firmware lib/modules usr/lib/xtables usr/sbin sbin; cp $S/init-installato init; cp $S/usb-ssh.sh usb.sh; cp $S/servizi $S/wifi-salva $S/stato $S/autonomo $S/sveglia-wifi $Q/extra/volume $Q/extra/trapezio $Q/extra/altoparlante bin/; cp ../guardia bin/; cp ../hdmi opt/; rm -f bin/scelta-trapezio bin/ssh-avvia
cp $M/sbin/wpa_supplicant bin/; cp $M/usr/sbin/iw $M/usr/sbin/xtables-legacy-multi bin/; for t in iptables-legacy ip6tables-legacy; do ln -sf xtables-legacy-multi bin/$t; done
cp -L $M/lib/ld-musl-aarch64.so.1 lib/; ln -sf ld-musl-aarch64.so.1 lib/libc.musl-aarch64.so.1
for l in libnl-3.so.200 libnl-genl-3.so.200 libpcsclite.so.1 libssl.so.3 libcrypto.so.3 libdbus-1.so.3 libxtables.so.12 libip4tc.so.2 libip6tc.so.2; do f=$(ls $M/usr/lib/$l $M/lib/$l 2>/dev/null | head -1); cp -L $f usr/lib/$l; done
cp $M/usr/lib/xtables/{libxt_conntrack,libxt_tcp,libxt_standard}.so usr/lib/xtables/
O=$(mktemp -d); tar xzf $Q/../img/per-il-pi/alp.tgz -C $O ./opt/skw_sdio_lite.ko ./opt/skw6316.ko ./lib/firmware; cp $O/opt/*.ko lib/modules/; cp -L $O/lib/firmware/SWT* lib/firmware/; rm -r $O
chmod 755 init usb.sh bin/*; cd ..; cp -a r-n r-s; : > r-s/soccorso; rm -rf r-s/opt r-s/bin/autonomo
for v in n s; do find r-$v -exec touch -hd @1766620800 {} +; (cd r-$v; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > ramdisk-$v.gz; done
# --- albero dei dispositivi: come S, ma con la memoria interna collegata. In prova resta di sola lettura (prova=1)
BA=$(fdtget -t s $C/f300-S.dtb /chosen bootargs | sed 's/ durata=[0-9]*//g; s/ volte=[0-9]*//g; s/ initcall_debug//; s/loglevel=8/loglevel=4/'); for v in inst prova; do cp $C/f300-S.dtb $v.dtb; fdtput -t s $v.dtb /dwmmc@ff390000 status okay; fdtput -t s $v.dtb /rk-headset status disabled; h(){ fdtget -t x $v.dtb /pinctrl/emmc/$1 phandle; }; fdtput -t s $v.dtb /dwmmc@ff390000 pinctrl-names default; fdtput -t x $v.dtb /dwmmc@ff390000 pinctrl-0 $(h emmc-clk) $(h emmc-cmd) $(h emmc-bus8); X="$BA durata=999999999 volte=1000 lampmax=10800 raff=60 tmax=65"; [ $v = prova ] && X="$X prova=1"; fdtput -t s $v.dtb /chosen bootargs "$X"; done
cp $C/kernel.lzma .; im='hash-1 { algo = "sha256"; };'
its(){ echo "/dts-v1/; / { description = \"Linux F300\"; #address-cells = <1>; images { kernel { data = /incbin/(\"kernel.lzma\"); type = \"kernel\"; arch = \"arm64\"; os = \"linux\"; compression = \"lzma\"; load = <0x280000>; entry = <0x280000>; $im }; fdt { data = /incbin/(\"$1.dtb\"); type = \"flat_dt\"; arch = \"arm64\"; compression = \"none\"; $im };"; for v in $2; do echo "rd$v { data = /incbin/(\"ramdisk-$v.gz\"); type = \"ramdisk\"; arch = \"arm64\"; os = \"linux\"; compression = \"none\"; $im };"; done; echo "}; configurations { default = \"${2%% *}\";"; for v in $2; do echo "$v { kernel = \"kernel\"; fdt = \"fdt\"; ramdisk = \"rd$v\"; };"; done; echo "}; };"; }
its inst "n s" > inst.its; its prova n > prova-n.its; its prova s > prova-s.its
for f in inst prova-n prova-s; do PATH=$PATH:$LX/scaricati/uboot/scripts/dtc $LX/scaricati/uboot/tools/mkimage -f $f.its $f.itb >/dev/null; done
# --- avvio
aarch64-linux-gcc -Os -Wall -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic -T $Q/scelta.ld -Wl,--build-id=none -o scelta.elf $S/scelta-solo-linux.c 2>&1 | grep -v RWX || true; aarch64-linux-objcopy -O binary scelta.elf ../scelta-solo-linux.bin
aarch64-linux-gcc -DTETTO=10830000 -Os -Wall -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic -T $PS/sentinella.ld -Wl,--build-id=none -o sentinella.elf $S/sentinella-installata.c 2>&1 | grep -v RWX || true; aarch64-linux-objcopy -O binary sentinella.elf sentinella.bin
python3 -c "print(','.join(map(str,open('sentinella.bin','rb').read())))" > s.inc; U=$Q/costruzione/ub-src; cmp -s s.inc $U/arch/arm/mach-rockchip/f300_sentinella.inc || { cp s.inc $U/arch/arm/mach-rockchip/f300_sentinella.inc; touch $U/arch/arm/mach-rockchip/board.c; }
(cd $U; make -j8 u-boot.bin > make.log 2>&1) || { tail $U/make.log; exit 1; }
# U-Boot per la prova in RAM: uguale a quello provato, ma copia 24 MB invece di 13
UR=$Q/costruzione/ub-ram; [ -d $UR ] || { cp -a $LX/scaricati/uboot $UR; sed -i 's/0x0a000000 0x00d00000/0x0a000000 0x01800000/' $UR/.config; }; grep -q 0x01800000 $UR/.config
aarch64-linux-gcc -DINRAM -DTETTO=10830000 -Os -Wall -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic -T $PS/sentinella.ld -Wl,--build-id=none -o sentinella-ram.elf $S/sentinella-installata.c 2>&1 | grep -v RWX || true; aarch64-linux-objcopy -O binary sentinella-ram.elf sentinella-ram.bin
python3 -c "print(','.join(map(str,open('sentinella-ram.bin','rb').read())))" > sr.inc; cmp -s sr.inc $UR/arch/arm/mach-rockchip/f300_sentinella.inc || { cp sr.inc $UR/arch/arm/mach-rockchip/f300_sentinella.inc; touch $UR/arch/arm/mach-rockchip/board.c; }
(cd $UR; BL31=$PS/bl31-originale/bl31.elf make -j8 > make.log 2>&1) || { tail $UR/make.log; exit 1; }
ls -l ramdisk-?.gz *.itb ../scelta-solo-linux.bin $U/u-boot.bin $UR/u-boot-rockchip-usb472.bin | awk '{print $5,$9}'
