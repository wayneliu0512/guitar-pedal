"""獨立撰寫的 ngspice 網表與 C++ 引擎逐點比對。需要 ngspice、numpy。"""
import subprocess,numpy as np,sys,os,math
D=sys.argv[1]; os.makedirs(D,exist_ok=True)
lp=lambda x:(81**x-1)/80
lim=lambda x:min(.9995,max(.0005,x))
TR="""
.subckt tri g p k
Cgp g p 2.4p
Cgk g k 2.3p
Bk x 0 V=2.242e-3*pow(ln(1+exp(min(3.4*(V(p,k)/103.2+V(g,k)),60)))/3.4+1e-30,1.26)
Bg y 0 V=6.177e-4*pow(ln(1+exp(min(9.901*V(g,k),60)))/9.901+1e-30,1.314)+8.025e-8
Big g k I=V(y)
Bip p k I=(V(x)-V(y))*pow(max(V(p,k),0),2)/(pow(max(V(p,k),0),2)+25)
.ends
.subckt el34x2 g p s
Be e 0 V=V(s)/60*ln(1+exp(min(60*(1/11+V(g)/V(s)),60)))+1e-30
Bp p 0 I=2*2/650*pow(V(e),1.35)*atan(0.5*(V(p)+sqrt(V(p)*V(p)+64))/24)
Bg g 0 I=2e-3*ln(1+exp(min(8*V(g),60)))/8
Bs s 0 I=2*pow(max(V(g)+V(s)/11,0),1.5)/4200
.ends
"""
def tone(pfx,inp,k,load):
    g,b,m,t,ma,pr=k
    t=lim(t);m=lim(m)
    return f"""R{pfx}s {inp} {pfx}s 33k
C{pfx}1 {inp} {pfx}t 470p
R{pfx}t1 {pfx}t {pfx}w {220e3*(1-t)}
R{pfx}t2 {pfx}w {pfx}b {220e3*t}
C{pfx}2 {pfx}s {pfx}b 22n
R{pfx}b {pfx}b {pfx}m {1e6*lim(lp(b))}
R{pfx}m1 {pfx}m {pfx}mw {22e3*(1-m)}
R{pfx}m2 {pfx}mw 0 {22e3*m}
C{pfx}3 {pfx}s {pfx}mw 22n
"""+(f"R{pfx}l {pfx}w 0 1meg\n" if load else "")
def net(amp,f,T,k):
    g,b,m,t,ma,pr=k; gg=lim(lp(g)); mm=lim(lp(ma)); n2=1700/4/16; n=math.sqrt(n2)
    return f"""* JCM800 2203
{TR}
Vin in 0 SIN(0 {amp} {f})
Voc oc 0 483
Rsrc oc bp 70
Cmain bp 0 100u
.ic v(bp)=BP0
R29 bp bpi 10k
C21a bpi 0 50u
R8s bpi b1 10k
C21b b1 0 50u
Vx2 bpi b2 0
R1 in g1 68k
R2 b1 p1 100k
R3 k1 0 2.7k
C3 k1 0 0.68u
X1 g1 p1 k1 tri
C2x p1 k1 100p
C3x p1 a0 22n
R5x a0 gt 470k
C4x a0 gt 470p
RV1a gt g2 {1e6*(1-gg)}
RV1b g2 0 {1e6*gg}
C5x gt g2 1n
R8 b1 p2 100k
R9 k2 0 10k
X2 g2 p2 k2 tri
C7 p2 a 22n
R10 a g3 470k
C8 a g3 470p
R11 g3 0 470k
R12 b2 p3 100k
R13 k3 0 820
X3 g3 p3 k3 tri
Rk4 k4 0 100k
Cf p3 b2 2.4p
X4 p3 b2 k4 tri0
.subckt tri0 g p k
Bk x 0 V=2.242e-3*pow(ln(1+exp(min(3.4*(V(p,k)/103.2+V(g,k)),60)))/3.4+1e-30,1.26)
Bg y 0 V=6.177e-4*pow(ln(1+exp(min(9.901*V(g,k),60)))/9.901+1e-30,1.314)+8.025e-8
Big g k I=V(y)
Bip p k I=(V(x)-V(y))*pow(max(V(p,k),0),2)/(pow(max(V(p,k),0),2)+25)
.ends
{tone('u','k4',k,True)}
Ek q 0 k4 0 1
{tone('zz','q',k,False)}
Rm1 zzw mw {1e6*(1-mm)}
Rm2 mw 0 {1e6*mm}
Ci mw gi 22n
Rg1 gi t 1meg
Rg2 gj t 1meg
Rkk kk t 470
Rtail t fb 10k
Cj gj fb 0.1u
Rpa bpi pa 82k
Rpb bpi pb 100k
C18 la lb 47p
Xa gi pa kk tri
Xb gj pb kk tri
Rfb0 fb 0 4.7k
Cpr fb pr 0.1u
Rpr pr 0 {22e3*max(.002,1-pr)}
Vbias bias 0 -44
Cla pa la 22n
Clb pb lb 22n
Rla la bias 220k
Rlb lb bias 220k
Rga la ga 2.8k
Rgb lb gb 2.8k
Cga ga va 2p
Cgb gb 0 30p
Cgc ga 0 30p
* 理想中央抽頭變壓器：va = bp + v , vb = bp - v
Eva va0 0 VALUE={{V(bp)+V(v)}}
Vsa va0 va 0
Evb vb0 0 VALUE={{V(bp)-V(v)}}
Vsb vb0 vb 0
Bv 0 v I=I(Vsb)-I(Vsa)
Bm bp 0 I=I(Vsa)+I(Vsb)+(V(bp)-V(sa))/500+(V(bp)-V(sb))/500
X5 ga va sa el34x2
X6 gb vb sb el34x2
Rsa bp9 sa 500
Rsb bp9 sb 500
Ebp9 bp9 0 bp 0 1
Csa sa 0 20n
Csb sb 0 20n
Lm v 0 5
Cw v 0 4n
Rfe v 0 3.75k
Rw v x 18
Ll x s 2.5m
Rvc s e1 {12.5*n2}
Le1 e1 e2 {.35e-3*n2}
Re1 e1 e2 {80*n2}
Le2 e2 e3 {1.1e-3*n2}
Re2 e2 e3 {30*n2}
Lr e3 0 {29e-3*n2}
Rr e3 0 {65*n2}
Cr e3 0 {72e-6/n2}
Etap tap 0 s 0 {1/(2*n)}
Rnfb tap fb 100k
.options reltol=1e-4 abstol=1e-9 vntol=1e-5 itl1=1000 itl4=200 method=gear
.control
op
tran 2u {T} 0 2u
wrdata {D}/sp.txt v(k4) v(s)
.endc
.end
""".replace(".ic v(bp)=BP0\n","")
cases=[("小訊號/中等音量",.01,440,(.6,.5,.6,.6,.35,.5)),("一般彈奏",.1,220,(.6,.5,.6,.6,.35,.5)),
 ("Gain 全開",.2,110,(1,.5,.5,.5,.3,.5)),("後級全開",.2,330,(.7,.5,.7,.7,1,.7)),("高頻",.1,2400,(.7,.5,.6,.6,.5,.5)),("1V 強力輸入",1.0,147,(.8,.4,.8,.7,.6,.9))]
fs=float(sys.argv[2]) if len(sys.argv)>2 else 192000
T=.05
def one(c):
    i,(name,a,f,k)=c; d=f'{D}/{i}'; os.makedirs(d,exist_ok=True)
    out=subprocess.run([sys.argv[3] if len(sys.argv)>3 else '/tmp/render','jcm800',str(fs),str(a),str(f),str(T),*map(str,k)],capture_output=True,text=True).stdout
    c=np.array([l.split() for l in out.split('\n') if l],float)
    open(f'{d}/n.cir','w').write(net(a,f,T,k).replace(D+'/sp.txt',d+'/sp.txt'))
    if os.path.exists(f'{d}/sp.txt'): os.remove(f'{d}/sp.txt')
    for opt in ('reltol=1e-4','reltol=1e-3','reltol=3e-3 gmin=1e-10'):   # ngspice 偶爾不收斂，放寬後重試；中止不可當成結果
        t=open(f'{d}/n.cir').read().replace('reltol=1e-4',opt); open(f'{d}/r.cir','w').write(t)
        r=subprocess.run(['ngspice','-b',f'{d}/r.cir'],capture_output=True,text=True)
        if 'aborted' not in r.stdout+r.stderr: break
    else: print(name,'ngspice 無法收斂，略過'); return
    try: s=np.loadtxt(f'{d}/sp.txt')
    except Exception: print(name,'ngspice 失敗',(r.stdout+r.stderr)[-1500:]); return
    q=np.sqrt(1700/4/16); res=[]
    for col,cc,sc in((1,1,1),(3,2,1/q)):
        y=np.interp(c[:,0],s[:,0],s[:,col])*sc; x=c[:,cc]; w=c[:,0]>.02
        e=x[w]-y[w]; dd=y[w]-y[w].mean(); res.append((20*np.log10(e.std()/dd.std()),np.corrcoef(x[w],y[w])[0,1],y[w].std(),x[w].std()))
    print(f"{name:12s} 前級誤差 {res[0][0]:6.1f} dB  喇叭端誤差 {res[1][0]:6.1f} dB  相關 {res[1][1]:.5f}  rms spice {res[1][2]:.2f} / 引擎 {res[1][3]:.2f} V")
from multiprocessing.pool import ThreadPool
ThreadPool(os.cpu_count()).map(one,enumerate(cases))
