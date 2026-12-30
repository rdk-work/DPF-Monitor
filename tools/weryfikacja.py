# Sprawdzanie zapisanych odpowiedzi sterownika.
"""Lokalny raport CFFB. Nie łączy się z samochodem i nie zapisuje danych ECU."""
import argparse
import csv
from collections import Counter
import hashlib
from pathlib import Path
import re

WATCH = ('0180','018B','229D63','221AD4','2211C1','221AC0','22163B','22167D',
         '2211BE','2210FB','22F40F','22105E','22F40B','22F433')
IDE = re.compile(r'IDE(?:004(?:27|30|31|32|33|34|35|36)|0036[5-8]|05883|05861|0223[46])|regener|wypalan|partikel|particle filter|filtr cz',re.I)

def analyze(paths):
    seen=set()
    counts={cmd:Counter() for cmd in WATCH}
    changes=[]
    files=rows=0
    for path in paths:
        raw=path.read_bytes()
        digest=hashlib.sha256(raw).digest()
        if digest in seen: continue
        seen.add(digest)
        try: lines=raw.decode('utf-8-sig').splitlines()
        except UnicodeDecodeError: lines=raw.decode('cp1250',errors='replace').splitlines()
        if not lines: continue
        if 'zapytanie;' not in lines[0]:
            print('Możliwe kanały VCDS w',path.name)
            for i,line in enumerate(lines,1):
                if IDE.search(line): print(i,line[:450])
            continue
        files+=1
        prev=None
        last={}
        for r in csv.DictReader(lines,delimiter=';'):
            if not r.get('status') or not r.get('ms','').isdigit(): continue
            t=int(r['ms'])
            if prev!=r['start_ms']: last={}; prev=r['start_ms']
            cmd=r['zapytanie']
            rows+=1
            if cmd in counts: counts[cmd][r['status']]+=1
            if r['status']!='OK': last.pop(cmd,None);continue
            val=r['wynik']
            if cmd in ('221156','22163B','2211B2','22114F','0105'):
                v=re.search(r'-?\d+(?:[,.]\d+)?',val)
                if not v: continue
                val=float(v[0].replace(',','.'))
            prior=last.get(cmd)
            old=prior[1] if prior and 0<=t-prior[0]<25000 else None
            event=None
            if cmd=='221156' and val==0 and old and old>0: event='Reset po %g km'%old
            if cmd=='22163B' and old==0 and val>0: event='Dotrysk 2 > 0'
            if cmd=='2211B2' and old is not None and old<=450<val: event='Temperatura > 450 C'
            if cmd in ('018B','229D63','221AD4','2211C1','221AC0') and val!=old: event=cmd+' '+val
            last[cmd]=(t,val)
            if event:
                def get(k):
                    x=last.get(k)
                    return x[1] if x and 0<=t-x[0]<25000 else '-'
                changes.append((path.name,t,event,get('0105'),get('2211B2'),get('22114F')))
    print('Pliki DPF bez duplikatów',files,'wiersze',rows)
    for k,c in counts.items(): print(k,dict(c) if c else 'brak próbek')
    print('Plik | ms | obserwacja | płyn C | przed DPF C | sadza obliczona g')
    for row in changes: print(*row,sep=' | ')
    print('Zdarzenia to obserwacje. Nie potwierdzają stanu regeneracji.')
    return changes

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('paths',nargs='+',type=Path)
    args=p.parse_args()
    analyze([f for path in args.paths for f in (sorted(path.glob('*.csv')) if path.is_dir() else [path])])
