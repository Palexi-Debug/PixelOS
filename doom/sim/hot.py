#!/usr/bin/env python3
"""Takte je Quellzeile: hot.py HOTDATEI ELF [N]  (Datei aus orsim -hot)"""
import subprocess, sys, os, collections
h=os.path.dirname(os.path.abspath(__file__)); t=h+'/../toolchain/install/bin/or1k-appotech-elf-addr2line'
v=[l.split() for l in open(sys.argv[1])]; o=subprocess.run([t,'-e',sys.argv[2]],input='\n'.join(a for a,_ in v),text=True,capture_output=True).stdout.split('\n')
c=collections.Counter()
for (a,n),l in zip(v,o): c[l.split(' ')[0]]+=float(n)
for l,n in c.most_common(int(sys.argv[3]) if len(sys.argv)>3 else 40):
    f,_,z=l.rpartition(':')
    try: src=open(f).read().split('\n')[int(z)-1].strip()[:90]
    except Exception: src=''
    print(f'{n:9.0f} {os.path.basename(f)}:{z} {src}')
