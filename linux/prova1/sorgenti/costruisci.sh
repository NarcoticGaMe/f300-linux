#!/bin/bash
# Ricostruisce tutto. Solo file locali: non parla con nessun dispositivo.
set -e; EXTRA="${EXTRA-}"
cd "$(dirname "$0")/../costruzione"; S=../sorgenti; LX=../..; A=~/f300-linux/analisi
. $LX/ambiente.sh
aarch64-linux-gcc -O2 -Wall -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I inc -I . -o schermo $S/schermo.c
aarch64-linux-gcc -O2 -Wall -Wno-parentheses -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I inc -I . -o guardia $S/guardia-provata.c
aarch64-linux-gcc -O2 -Wall -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I inc -I . -o suono $S/suono.c
aarch64-linux-gcc -DSIM -O2 -Wno-parentheses -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I inc -I . -o guardia-SIM $S/guardia-provata.c
aarch64-linux-gcc -DTETTO=1800 -O2 -Wno-parentheses -static -nostdlib -ffreestanding -fno-builtin -fno-stack-protector -I inc -I . -o guardia-T $S/guardia.c
aarch64-linux-strip schermo guardia guardia-T suono
# Sentinella (quarto core), poi U-Boot che la contiene. Prima la T (prova termica: tetto 1830 s, in piu' controlla il calore), poi la normale (125 s)
UB=$LX/scaricati/uboot
# S e gli altri: guardia e sentinella PROVATE sul proiettore il 26/12 (file -provata.c, da non cambiare). T: versioni nuove, ancora da provare
uboot(){ # millisecondi di tetto, sorgente
  aarch64-linux-gcc -DTETTO=$1 -Os -Wall -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic -T $S/sentinella.ld -Wl,--build-id=none -o sentinella.elf $S/$2; aarch64-linux-objcopy -O binary sentinella.elf sentinella.bin
  python3 -c "print(','.join(map(str,open('sentinella.bin','rb').read())))" > s.inc; cmp -s s.inc $UB/arch/arm/mach-rockchip/f300_sentinella.inc || { cp s.inc $UB/arch/arm/mach-rockchip/f300_sentinella.inc; touch $UB/arch/arm/mach-rockchip/board.c; }
  (cd $UB; BL31=~/f300-linux/linux/prova1/sorgenti/bl31-originale/bl31.elf make -j8 >make.log 2>&1) || { tail $UB/make.log; exit 1; }; }
uboot 1830000 sentinella.c; cp $UB/u-boot-rockchip-usb472.bin u-boot-T.bin; cp sentinella.bin sentinella-T.bin; uboot 125000 sentinella-provata.c
ram(){ # nome [usb] [simulazione]
  rm -rf r-$1; mkdir -p r-$1/{bin,proc,sys,dev,run,dbg,tmp}
  cp $LX/scaricati/bb/bin/busybox.static r-$1/bin/busybox; cp schermo r-$1/bin/; cp $S/init r-$1/init
  ln -s busybox r-$1/bin/sh
  [ "$2" = usb ] && cp $S/usb.sh r-$1/; [ "$3" = sim ] && touch r-$1/simulazione
  chmod 755 r-$1/init r-$1/bin/* $( [ -e r-$1/usb.sh ] && echo r-$1/usb.sh )
  find r-$1 -exec touch -hd @1766620800 {} +
  (cd r-$1; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > ramdisk-$1.gz; }
ram A no; ram B usb; ram SIM no sim; ram C usb; cp guardia suono r-C/bin/; cp $S/init-immagine r-C/init; chmod 755 r-C/init r-C/bin/*
find r-C -exec touch -hd @1766620800 {} +; (cd r-C; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > ramdisk-C.gz; cp ramdisk-C.gz ramdisk-D.gz
PATH=$PATH:$LX/scaricati/tc-musl/bin aarch64-buildroot-linux-musl-gcc -static -Os -s -Wall -o eventi $S/eventi.c
PATH=$PATH:$LX/scaricati/tc-musl/bin aarch64-buildroot-linux-musl-gcc -static -Os -s -Wall -o pannello $S/pannello.c
rm -rf r-S; cp -a r-C r-S; cp eventi pannello r-S/bin/; cp $S/prova.sh r-S/bin/prova; cp $S/autonomo r-S/bin/autonomo; cp $S/trapezio.sh r-S/bin/trapezio; cp $S/scelta-trapezio.sh r-S/bin/scelta-trapezio; cp $LX/scaricati/dropbear/dropbear-2026.95/dropbearmulti r-S/bin/dropbear; ln -sf dropbear r-S/bin/dropbearkey; cp $S/ssh-avvia.sh r-S/bin/ssh-avvia; cp $S/sveglia-wifi.sh r-S/bin/sveglia-wifi; mkdir -p r-S/etc/ssh r-S/root; cp ~/f300-linux/chiave-ssh/proiettore.pub r-S/etc/ssh/authorized_keys; chmod 700 r-S/etc/ssh; chmod 600 r-S/etc/ssh/authorized_keys; echo "root:*:0:0:root:/root:/bin/sh" > r-S/etc/passwd; echo "root:x:0:" > r-S/etc/group; echo /bin/sh > r-S/etc/shells; chmod 700 r-S/root; mkdir -p r-S/opt; cp $LX/scaricati/miei/hdmi ../img/hdmi.edid ../img/hdmi-1080.edid r-S/opt/; chmod 755 r-S/opt/hdmi; cp $S/usb-rete.sh r-S/usb.sh; chmod 755 r-S/bin/* r-S/usb.sh; find r-S -exec touch -hd @1766620800 {} +; (cd r-S; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > ramdisk-S.gz
rm -rf r-T; cp -a r-S r-T; cp guardia-T r-T/bin/guardia; chmod 755 r-T/bin/guardia; find r-T -exec touch -hd @1766620800 {} +; (cd r-T; find . | sort | cpio -o -H newc -R 0:0 --quiet) | gzip -9n > ramdisk-T.gz
[ -e kernel.lzma ] || xz --format=lzma -9e -k -c $A/boot/kernel > kernel.lzma
BA="$(fdtget $A/dtbs/dtb-0.dtb /chosen bootargs)"
for v in A B C D S T; do X="$EXTRA"; [ $v = C ] && X="$EXTRA panic=0 durata=420"; [ $v = S ] && X="$EXTRA panic=0 durata=7200 volte=6"; [ $v = T ] && X="$EXTRA panic=0 durata=10800 volte=6 lampmax=1800 raff=300 tmax=65"; [ $v = D ] && X="$EXTRA panic=0 durata=200 misura=1"   # panic=0: fermo -> guardiano hardware, che spegne anche la lampada
  cp $A/dtbs/dtb-0.dtb f300-$v.dtb
  fdtput -t s f300-$v.dtb /dwmmc@ff390000 status disabled      # memoria interna scollegata
  fdtput -t s f300-$v.dtb /watchdog@ff1e0000 status okay        # guardiano hardware
  for n in /rng@ff0b0000 /crypto@ff0b0000; do fdtput -t s f300-$v.dtb $n status disabled; done   # blocca il bus: zona sicura
  fdtput -t s f300-$v.dtb /dwmmc@ff370000 status disabled      # microSD scollegata
  fdtput -t s f300-$v.dtb /chosen bootargs "$(echo "$BA" | sed 's#earlycon=[^ ]* ##;s# init=/init# rdinit=/init nr_cpus=3 loglevel=8 initcall_debug panic=5 durata=300 '"$X"'#')"
  fdtput -t x f300-$v.dtb /wireless-wlan bl_en_gpio 0x67 0x14 0x1   # LAMPADA: il driver che la accende non la tocca piu' (usa il piedino dell'altoparlante)
  fdtput -t x f300-$v.dtb /reserved-memory/ramoops@110000 reg 0 0x30000000 0 0xf0000   # registro lontano dalla zona riscritta da ogni invio
  fdtput -cp f300-$v.dtb /reserved-memory/sentinella@30100000; fdtput -t x f300-$v.dtb /reserved-memory/sentinella@30100000 reg 0 0x30100000 0 0x10000; fdtput f300-$v.dtb /reserved-memory/sentinella@30100000 no-map   # sentinella sul quarto core
  # USB: il transceiver resta come lo lascia la ROM (funziona anche senza il filo dei 5 V); il driver del kernel lo spegnerebbe
  fdtput -t s f300-$v.dtb /syscon@ff2c0000/usb2-phy@100/otg-port status disabled; for p in phys phy-names; do fdtput -d f300-$v.dtb /usb@ff300000 $p; done
  # Pannello (solo S): il kernel non tocca reset/enable/SPI (lo lascerebbe in reset); lo avvia /bin/pannello come il bootloader originale
  [[ $v = [ST] ]] && for p in enable-gpios reset-gpios spi-sdi-gpios spi-scl-gpios spi-cs-gpios rockchip,cmd-type; do fdtput -d f300-$v.dtb /panel $p; done
  [ $v != A ] && fdtput -t s f300-$v.dtb /usb@ff300000 dr_mode peripheral
  sed "s/@V@/$v/g" $S/linux.its > linux-$v.its
  mkimage=$LX/scaricati/uboot/tools/mkimage; PATH=$PATH:$LX/scaricati/uboot/scripts/dtc $mkimage -f linux-$v.its linux-$v.itb >/dev/null
done
for m in a b c; do aarch64-linux-gcc -c $( [ $m = b ] && echo -DGUARDIANO ) -o mini-$m.o $S/$( [ $m = c ] && echo mini-c.S || echo mini.S ); aarch64-linux-ld -Ttext=0 -o mini-$m.elf mini-$m.o; aarch64-linux-objcopy -O binary mini-$m.elf mini-$m.bin; done
for r in 0 7; do aarch64-linux-gcc -c -DRPL=$r -o mini-d$r.o $S/mini-d.S; aarch64-linux-ld -Ttext=0 -o mini-d$r.elf mini-d$r.o; aarch64-linux-objcopy -O binary mini-d$r.elf mini-d$r.bin; done
aarch64-linux-gcc -Os -Wall -ffreestanding -fno-builtin -nostdlib -static -mgeneral-regs-only -mstrict-align -fno-stack-protector -fno-pic ${TEMPI:--DN=3500 -DZERO=400 -DUNO=1000 -DGAP=400 -DINIZIO=2000} -T $S/lettore.ld -Wl,--build-id=none -o lettore.elf $S/lettore.c 2>/dev/null; aarch64-linux-objcopy -O binary lettore.elf lettore.bin
python3 $S/unisci.py
