#!/usr/bin/env python3
"""Legge la shell seriale del Linux in RAM. Solo comandi di lettura. Esce su stdout (salvato anche in shell-*.txt)."""
import os,sys,time,glob,tty,select,datetime
D=os.path.dirname(os.path.abspath(__file__)); S=open(D+'/shell-'+datetime.datetime.now(datetime.timezone.utc).strftime('%H%M%S')+'.txt','ab',buffering=0)
CMD=['echo ventola=$(cat /sys/class/gpio/gpio17/value); grep -E "gpio-(4|17) " /dbg/gpio; cat /sys/class/thermal/thermal_zone*/temp; ls -l /dev/watchdog*; cat /run/testo /run/schermo.log /run/usb; uptime',
'cat /proc/cmdline; dmesg | grep PROVA1',
'dmesg','cat /proc/meminfo; cat /proc/cpuinfo; cat /proc/interrupts','cat /proc/partitions; ls /sys/block; cat /dbg/gpio',
'cat /dbg/dri/0/summary /dbg/dri/0/state; for c in /sys/class/drm/*/status; do echo $c $(cat $c); done; cat /sys/class/drm/*/modes',
'cat /proc/bus/input/devices','cat /proc/asound/cards /proc/asound/devices /proc/asound/pcm','for f in /sys/bus/sdio/devices/*/uevent /sys/bus/mmc/devices/*/uevent; do echo $f; cat $f; done; ls /sys/class/net /sys/class/rfkill',
'find /sys/class/motor /sys/class/leds /sys/class/backlight /sys/class/pwm -maxdepth 2','cat /dbg/regulator/regulator_summary','cat /dbg/clk/clk_summary','for f in /sys/bus/i2c/devices/*/name /sys/bus/iio/devices/*/name; do echo $f $(cat $f); done',
'ls -l /run/pstore; head -c 60000 /run/pstore/*','ls /sys/bus/platform/devices; ls /dev','echo ventola=$(cat /sys/class/gpio/gpio17/value); cat /sys/class/thermal/thermal_zone*/temp; dmesg | tail -40']
p=glob.glob('/dev/ttyACM*')[0]; fd=os.open(p,os.O_RDWR|os.O_NOCTTY|os.O_NONBLOCK); tty.setraw(fd)
def leggi(m,fin=None):
    b=b''; e=time.time()+m
    while time.time()<e:
        if select.select([fd],[],[],.3)[0]:
            try: x=os.read(fd,65536)
            except BlockingIOError: continue
            b+=x; S.write(x); os.fsync(S.fileno())
            if fin and fin in b: break
    return b
time.sleep(.5); os.write(fd,b'\nstty -echo\n'); leggi(2)
for i,c in enumerate(CMD):
    try:
        os.write(fd,(c+f' 2>&1; echo FI""NE{i}\n').encode()); b=leggi(25,b'FINE%d'%i)
    except OSError as e: print('shell persa',e); break
    print(f'=== {i}: {c[:70]}'); print(b.decode(errors='replace').replace('\r',''),flush=True)
