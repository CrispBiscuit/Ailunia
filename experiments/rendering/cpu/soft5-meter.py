"""Measure the visible launcher, clock, volume, power and a calendar, including umbriel and children."""
from pathlib import Path
from PIL import Image,ImageChops,ImageStat
import csv,os,time,sys,subprocess,io
import footprint
p,root,exe=map(Path,sys.argv[1:4])
pid=int(p.name)
assert Path(os.environ['XDG_RUNTIME_DIR'])==root and (p/'exe').resolve()==exe
app,app_start,comp,comp_start=footprint.init(pid)
assert app==pid
def run(*cmd):
    return subprocess.run(cmd,capture_output=True,timeout=8,check=True)
def image(geo=None):
    args=['grim','-t','ppm']
    if geo:args.extend(['-g',geo])
    data=run(*args,'-').stdout
    return Image.open(io.BytesIO(data)).convert('RGB')
def capture(name):
    im=image()
    assert im.size==(1280,720)
    im.save(root/('hot-'+name+'.png'))
    return im
def measure(phase):
    shell=footprint.family(app,app_start)
    comp_row=footprint.read(comp)
    comp_t,_,comp_cpu=footprint.info(comp)
    assert comp_t==comp_start
    r=(p/'stat').read_text().rsplit(')',1)[1].split()
    w.writerow([phase,round((time.monotonic()-start)*1000),*shell,*comp_row,comp_cpu,int(r[7]),int(r[9])])
    f.flush()
def window(phase,n):
    now=time.monotonic()
    for i in range(n):
        time.sleep(max(0,now+i-time.monotonic()))
        measure(phase)
def toggle(action,seq):
    args=[str(exe.parent/'ailuniactl'),'panel-'+action,'control-center']
    if action=='open':args+=['calendar']
    t0=time.monotonic_ns()
    with subprocess.Popen(args,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True) as proc:
        while time.monotonic_ns()-t0<6*10**9:
            im=image('482,132 316x238')
            diff=ImageChops.difference(im,before)
            delta=max(ImageStat.Stat(diff).mean)
            if (action=='open' and delta>8)or(action=='close' and delta<.8):break
        else:raise AssertionError((action,delta))
        latency=round((time.monotonic_ns()-t0)/1e6,3)
        reply,err=proc.communicate(timeout=6)
        assert proc.returncode==0 and reply.strip()=='ok',(reply,err)
    print('visible_ms',seq,action,latency,round(delta,3),flush=True)
    time.sleep(1.05)
    measure(action+str(seq))
names=footprint.header[:footprint.header.index('umbriel_threads')]
extra=['comp_threads',*['comp_'+k+'_KiB' for k in footprint.names],'comp_cpu_ticks','minor','major']
print('CLK_TCK',os.sysconf('SC_CLK_TCK'),flush=True)
time.sleep(6)
with (root/'hot-samples.csv').open('w') as f:
    w=csv.writer(f,lineterminator='\n'); w.writerow(names+extra)
    start=time.monotonic()
    window('normal',65)
    idle=capture('idle')
    before=image('482,132 316x238')
    for n in (1,2,3):
        toggle('open',n)
        if n==1:
            capture("calendar")
            window('calendar',5)
        toggle('close',n)
    time.sleep(6)
    window('closed',31)
    back=capture('closed')
    assert ImageChops.difference(idle,back).crop((0,90,1280,720)).getbbox() is None
    print('Restored wallpaper',flush=True)
