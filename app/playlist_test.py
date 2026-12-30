"""Run a fixed sequence and a rollover at each music preset, at full master."""
from pathlib import Path
import os,re,subprocess
host=Path(__file__).resolve().parent/'build'/'host'
exe=host/('radio-farshore_host.exe' if os.name=='nt' else 'radio-farshore_host')
env=dict(os.environ,RADIO_DIAL='1',RADIO_SEED='12345',RADIO_TRACE='1')
for var in ['RADIO_STYLE','RADIO_DRY','RADIO_TEST_TX']:env.pop(var,None)
for station,preset,n,seconds in [('ZH',0,4,225),('JA',1,3,160),('RU',2,5,425),('AR',3,2,115),('PIXEL',4,8,412),('EN',5,4,395),('CLASSIC',6,3,380),('KZ',1,2,150),('SICILIA',2,5,250)]:
    script=host/('rotate-'+station+'.txt')
    commands='master 4096\n'
    if station in ('KZ','SICILIA'):commands+='spin ALGO 1\ntap ENV\ntapkey 2\ntap HOME\n'
    if preset:commands+=f'spin PRESET {preset}\n'
    script.write_text(commands+f'wait {seconds*1000}\n',encoding='ascii')
    run=subprocess.run([exe,script,host],env=env,text=True,capture_output=True,timeout=60)
    log=run.stderr
    (host/('rotate-'+station+'.log')).write_text(log)
    assert run.returncode==0,log[-500:]
    songs=[tuple(map(int,x)) for x in re.findall(r'^(\d+) '+station+r' MUSIC track=(\d+) offset_ms=(\d+)',log,re.M)]
    print(station,songs,flush=True)
    assert len(songs)>n and all(x[1]==i%n for i,x in enumerate(songs))
    assert all(not b[2] and a[1]!=b[1] for a,b in zip(songs,songs[1:]))
    speech=[int(t) for t in re.findall(r'^(\d+) \w+ (?:FE)?MALE ',log,re.M)]
    for a,b in zip(songs,songs[1:]):
        count=sum(a[0]<t<b[0] for t in speech)
        assert count in ((0,) if station in ('KZ','CLASSIC','SICILIA','PIXEL') else (2,3)),count

# Tune away and back, including two stations sharing slot 1 on different bands.
script=host/'return-music.txt'
script.write_text('master 4096\nwait 10000\nspin ALGO 1\ntap ENV\ntapkey 2\ntap HOME\nspin PRESET 1\nwait 3000\n'
                  'spin ALGO 1\ntap ENV\ntapkey 0\ntap HOME\nwait 10000\nspin ALGO 1\ntap ENV\ntapkey 2\ntap HOME\nwait 3000\n')
run=subprocess.run([exe,script,host],env=env,text=True,capture_output=True,timeout=30,check=True)
returned=re.findall(r' (ZH|KZ) MUSIC track=(\d+)',run.stderr)
print('return',returned)
assert returned==[('ZH','0'),('KZ','0'),('ZH','1'),('KZ','1')],run.stderr

# Enter Pixel, switch to a spoken music preset and return. No cursor leakage.
script=host/'return-pixel.txt'
script.write_text('master 4096\nspin PRESET 4\nwait 4500\nspin PRESET 1\nwait 15000\nspin PRESET -1\nwait 4500\n')
run=subprocess.run([exe,script,host],env=env,text=True,capture_output=True,timeout=30,check=True)
tracks=re.findall(r' (PIXEL|EN) MUSIC track=(\d+)',run.stderr)
print('pixel return',tracks)
assert tracks==[('PIXEL','0'),('EN','0'),('PIXEL','1')],run.stderr
