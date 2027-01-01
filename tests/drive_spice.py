# 用 ngspice 跑同一份電路，和引擎逐點比對：drive_spice.py <drive_test 路徑>
import subprocess,sys,tempfile,glob,os,math,bisect
from multiprocessing.pool import Pool
def one(c):
    b=c[:-4]; r=subprocess.run(['ngspice','-b',c],capture_output=True,text=True)
    if not os.path.exists(b+'.sp'): return 1,os.path.basename(b)+' ngspice 失敗 '+r.stdout[-400:]+r.stderr[-600:]
    s=[tuple(map(float,l.split()[:2])) for l in open(b+'.sp')]; x=[a for a,_ in s]; e=p=n=0
    for l in open(b+'.txt'):
        t,y=map(float,l.split())
        if t<.005 or t>x[-1]: continue
        i=max(1,bisect.bisect_left(x,t)); q=s[i-1][1]+(s[i][1]-s[i-1][1])*(t-x[i-1])/(x[i]-x[i-1]); e+=(y-q)**2; p+=q*q; n+=1
    db=10*math.log10(e/p); return db>-40 or x[-1]<.0299, f'{os.path.basename(b):8s} 波形誤差 {db:6.1f} dB  rms {math.sqrt(p/n):.3f} V  模擬到 {x[-1]*1e3:.0f} ms'
if __name__=='__main__':
    d=tempfile.mkdtemp(); subprocess.run([sys.argv[1],'spice',d],check=True)
    with Pool() as pool: r=pool.map(one,sorted(glob.glob(d+'/*.cir')),1)
    for _,m in r: print(m)
    sys.exit(sum(b for b,_ in r))
