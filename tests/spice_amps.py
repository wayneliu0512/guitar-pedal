"""Deluxe Reverb / AC30 / Dual Rectifier：依線路圖另外手寫的 ngspice 網表，與 C++ 引擎逐點比對。
用法：python3 spice_amps.py 暫存資料夾 render執行檔 [fs]"""
import subprocess,numpy as np,sys,os,math
from multiprocessing.pool import ThreadPool
D,REN=sys.argv[1:3]; FS=float(sys.argv[3]) if len(sys.argv)>3 else 192000
lp=lambda x:(81**x-1)/80
lim=lambda x:min(.9995,max(.0005,x))
IG="6.177e-4*pow(ln(1+exp(min(9.901*V(g,k),60)))/9.901+1e-30,1.314)+8.025e-8"
LIB=f"""
.subckt ax7 g p k
Cgp g p 2.4p
Cgk g k 2.3p
Xc g p k ax7c
.ends
.subckt ax7c g p k
Bk x 0 V=2.242e-3*pow(ln(1+exp(min(3.4*(V(p,k)/103.2+V(g,k)),60)))/3.4+1e-30,1.26)
Bg y 0 V={IG}
Big g k I=V(y)
Bip p k I=(V(x)-V(y))*pow(max(V(p,k),0),2)/(pow(max(V(p,k),0),2)+25)
.ends
.subckt at7 g p k
Cgp g p 2.4p
Cgk g k 2.3p
Be e 0 V=max(V(p,k),1e-3)/231.05*ln(1+exp(min(60,231.05*(1/77.09+V(g,k)/sqrt(300+V(p,k)*V(p,k))))))+1e-30
Bip p k I=2/320.1*pow(V(e),1.077)
Bg y 0 V={IG}
Big g k I=V(y)-8.025e-8
.ends
"""
T={'6V6':(10.70,1.310,1672.,4500.,41.16,12.7),'EL84':(21.29,1.240,401.7,4500.,111.04,17.9),'6L6':(9.88,1.442,1686.6,4500.,30.98,19.4)}
def power(t,n,Zpp,Zs,sp,Cc,Rs,Rscr,bias,ot=1):
    mu,ex,kg1,kg2,kp,kvb=T[t]; n2=Zpp/4/Zs; z=Zpp/1700; Re,L1,R1,L2,R2,Rr,Lr,Cr=sp
    return f"""
.subckt pt g p s k
Be e 0 V=V(s,k)/{kp}*ln(1+exp(min(60,{kp}*({1/mu}+V(g,k)/V(s,k)))))+1e-30
Bp p k I={n}*2/{kg1}*pow(V(e),{ex})*atan(0.5*(V(p,k)+sqrt(V(p,k)*V(p,k)+64))/{kvb})
Bg g k I={n}*1e-3*ln(1+exp(min(8*V(g,k),60)))/8
Bs s k I={n}*pow(max(V(g,k)+V(s,k)/{mu},1e-12),{ex})/{kg2}
.ends
CcA pa la {Cc}
CcB pb lb {Cc}
RlA la vbias 220k
RlB lb vbias 220k
Vbias vbias 0 {bias}
RsA la ga {Rs/n}
RsB lb gb {Rs/n}
CgA ga va {n}p
CgA2 ga 0 {15*n}p
CgB gb 0 {15*n}p
XA ga va sa kp pt
XB gb vb sb kp pt
RscA bp sa {Rscr/n}
RscB bp sb {Rscr/n}
CscA sa 0 {20e-9*500/(Rscr/n)}
CscB sb 0 {20e-9*500/(Rscr/n)}
Eva va0 0 VALUE={{V(bp)+V(v)}}
Vsa va0 va 0
Evb vb0 0 VALUE={{V(bp)-V(v)}}
Vsb vb0 vb 0
Bv 0 v I=I(Vsb)-I(Vsa)
Bm bp 0 I=I(Vsa)+I(Vsb)
Lm v 0 {5*z}
Cw v 0 {4e-9/z}
Rfe v 0 {3.75e3*z}
Rw v x {18*z}
Ll x s {2.5e-3*z}
Rvc s e1 {Re*n2}
Le1 e1 e2 {L1*n2}
Re1 e1 e2 {R1*n2}
Le2 e2 e3 {L2*n2}
Re2 e2 e3 {R2*n2}
Lr e3 0 {Lr*n2}
Rr e3 0 {Rr*n2}
Cr e3 0 {Cr/n2}
Eout out 0 s 0 {1/math.sqrt(n2)}
"""
def pi(tb,ra,rb,rk,rt,cg):
    return f"Xpa gi pa ck {tb}\nXpb gj pb ck {tb}\nRpa pi pa {ra}\nRpb pi pb {rb}\nRg1 gi tt 1meg\nRg2 gj tt 1meg\nRck ck tt {rk}\nRtl tt fb {rt}\nCj gj fb {cg}\n"
S1=(6.5,.18e-3,40,.45e-3,14,38,18e-3,140e-6); S2=(12.5,.35e-3,80,1.0e-3,28,75,44e-3,90e-6); S4=(12.5,.35e-3,80,1.1e-3,30,65,29e-3,72e-6)
def deluxe(k):
    g,b,m,t,ma,pr=k; v=lim(lp(g)); t=lim(lp(t)); b=lim(lp(b))
    return f"""Voc oc 0 437
Rsrc oc bp 210
Cm bp 0 32u
R_c bp pi 10k
C_c pi 0 16u
I_c pi 0 1.0m
R_d pi d 10k
C_d d 0 16u
I_d d 0 1.3m
Ri in g1 34k
X1 g1 p1 k1 ax7
Rp1 d p1 100k
Rk1 k1 0 1.5k
Ck1 k1 0 25u
Ct p1 tt1 250p
Rsl p1 sl 100k
Rt1 tt1 tw {250e3*(1-t)}
Rt2 tw tb {250e3*t}
Cb sl tb 0.1u
Rb tb tm {250e3*b}
Cmd sl tm 0.047u
Rm tm 0 6.8k
Rv1 tw g2 {1e6*(1-v)}
Rv2 g2 0 {1e6*v}
Cbr tw g2 47p
X2 g2 p2 k2 ax7
Rp2 d p2 100k
Rk2 k2 0 1640
Ck2 k2 0 25u
Cc2 p2 rm 0.02u
Rrm rm g3 3.3meg
Crm rm g3 10p
Rg3 g3 0 220k
Rg3b g3 0 470k
X3 g3 p3 k3 ax7
Rp3 d p3 100k
Rk3 k3 0 1640
Ck3 k3 0 25u
Cc3 p3 drv 0.1u
Rint drv 0 50k
Rld drv 0 440k
Ebuf q 0 drv 0 1
Rmix q mx 220k
Rmx2 mx 0 260k
Cin mx gi 0.001u
{pi('at7','82k','100k','470','22k','0.1u')}Rfb0 fb 0 47
Rnfb out fb 820
Vkp kp 0 0
"""+power('6V6',1,6600,8,S1,'0.1u',1500,470,-35)
def voxtone(p,i,t,b):
    return f"C{p}1 {i} {p}t 50p\nR{p}s {i} {p}s 100k\nR{p}t1 {p}t {p}w {1e6*(1-t)}\nR{p}t2 {p}w {p}q {1e6*t}\nC{p}2 {p}s {p}q 22n\nC{p}3 {p}s {p}m 22n\nR{p}b1 {p}q {p}m {1e6*b}\nR{p}b2 {p}m 0 {1e6*(1-b)}\nR{p}m {p}m 0 10k\n"
def ac30(k):
    g,b,m,t,ma,pr=k; v=lim(lp(g)); t=lim(lp(t)); b=lim(lp(b))
    return f"""Voc oc 0 349
Rsrc oc bp 125
Cm bp 0 32u
Ra bp pi 22k
Ca pi 0 8u
Ia pi 0 .25m
Rb bp h1 22k
Cb bp9 0 1p
Rb9 bp9 0 1meg
Cb1 h1 0 8u
Ib h1 0 1.3m
Rc bp h2 10k
Cc9 h2 0 32u
Ri in g1 34k
X1 g1 p1 k1 ax7
Rp1 h1 p1 220k
Rk1 k1 0 3k
Ck1 k1 0 25u
C3 p1 a 500p
Rv1 a g2 {5e5*(1-v)}
Rv2 g2 0 {5e5*v}
Cbr a g2 100p
X2 g2 p2 k2 ax7
Rp2 h2 p2 100k
Rk2 k2 0 1.5k
Ck2 k2 0 25u
Cf p2 h2 2.4p
X3 p2 h2 drv ax7c
Rk3 drv 0 56k
{voxtone('u','drv',t,b)}Rul uw 0 440k
Ebuf q 0 drv 0 1
{voxtone('y','q',t,b)}R9 yw mx 220k
R7 mx 0 220k
C5 mx gi 0.047u
{pi('ax7','100k','100k','1.2k','47k','0.047u')}Rfb0 fb 0 1
Rcut la cq {250e3*lim(lp(1-pr))}
Ccut cq lb 4.7n
Rkp kp 0 50
Ckp kp 0 250u
"""+power('EL84',2,4000,16,S2,'0.15u',1500,100,0)
def mtone(p,i,t,m,b,pr):
    return f"C{p}1 {i} {p}t 680p\nR{p}s {i} {p}s 47k\nR{p}t1 {p}t {p}w {220e3*(1-t)}\nR{p}t2 {p}w {p}b {220e3*t}\nC{p}2 {p}s {p}b 20n\nR{p}b {p}b {p}m {1e6*b}\nR{p}m1 {p}m {p}n {25e3*(1-m)}\nR{p}m2 {p}n 0 {25e3*m}\nC{p}3 {p}s {p}n 20n\nR{p}p {p}w {p}r 22k\nC{p}p {p}r {p}r2 3n\nR{p}p2 {p}r2 0 {25e3*lim(pr)}\n"
def recto(k):
    g,b,m,t,ma,pr=k; v=lim(lp(g)); t=lim(t); m=lim(m); b=lim(lp(b)); ma=lim(lp(ma))
    return f"""Voc oc 0 473
Rsrc oc bp 75
Cm bp 0 110u
R_1 bp pi 3.9k
C_1 pi 0 30u
R_2 pi d 6.8k
C_2 d 0 30u
R_3 d e 4.7k
C_3 e 0 30u
Ri in g1 1k
X1 g1 p1 k1 ax7
Rp1 e p1 220k
Rk1 k1 0 1.8k
Ck1 k1 0 1u
C2 p1 a 20n
Ra a 0 2.2meg
Rpd a q0 680k
Cpd a q0 2n
Rpd2 a q0 2.2meg
Cpd2 a q0 82p
Rv1 q0 w {1e6*(1-v)}
Rv2 w 0 {1e6*v}
Cbr q0 w 1n
Rgs w g2 470k
Cgs g2 0 20p
X2 g2 p2 k2 ax7
Rp2 d p2 100k
Rk2 k2 0 1.8k
Ck2 k2 0 1u
C10 p2 b1 20n
R12 b1 g3 470k
R13 g3 0 1meg
X3 g3 p3 k3 ax7
Rp3 d p3 100k
C11 d p3 1n
Rk3 k3 0 39k
C12 p3 h 20n
R17 h 0 330k
R16 h g4 220k
X4 g4 p4 k4 ax7
Rp4 pi p4 220k
Rk4 k4 0 1.8k
Ck4 k4 0 1u
Cf p4 pi 2.4p
X5 p4 pi drv ax7c
Rk5 drv 0 100k
{mtone('u','drv',t,m,b,pr)}Rul uw 0 1meg
Ebuf q 0 drv 0 1
{mtone('y','q',t,m,b,pr)}Rma yw mw {1e6*(1-ma)}
Rmb mw 0 {1e6*ma}
Rmc mw 0 1meg
Cin mw gi 20n
{pi('ax7','82k','90k','470','10k','0.1u')}Rfb0 fb 0 4.7k
Cpa pa pi 120p
Cpb pb pi 120p
Cpp pa pb 75p
Vkp kp 0 0
"""+power('6L6',2,1900,16,S4,'47n',1500,1000,-51)
AMPS={'deluxe':deluxe,'ac30':ac30,'recto':recto}; TL=.05
CASES=[('deluxe',.02,330,(.4,.5,.5,.6,1,.5)),('deluxe',.1,110,(.6,.5,.5,.6,1,.5)),('deluxe',.3,196,(1,.6,.5,.7,1,.5)),
       ('ac30',.02,330,(.4,.5,.5,.5,1,.5)),('ac30',.1,110,(.7,.5,.5,.6,1,.3)),('ac30',.3,247,(1,.4,.5,.7,1,.7)),
       ('recto',.01,330,(.4,.5,.5,.5,.3,.5)),('recto',.1,82.4,(.7,.5,.5,.6,.4,.5)),('recto',.3,196,(1,.6,.3,.7,.8,.8))]
def one(c):
    i,(a,A,f,k)=c; d=f'{D}/a{i}'; os.makedirs(d,exist_ok=True)
    o=subprocess.run([REN,a,str(FS),str(A),str(f),str(TL),*map(str,k)],capture_output=True,text=True).stdout
    e=np.array([l.split() for l in o.split('\n') if l],float)
    body=f"* {a}\n{LIB}\nVin in 0 SIN(0 {A} {f})\n{AMPS[a](k)}"
    for opt in ('reltol=1e-4','reltol=1e-3','reltol=3e-3 gmin=1e-10'):
        open(f'{d}/n.cir','w').write(body+f".options {opt} abstol=1e-9 vntol=1e-5 itl1=1000 itl4=200 method=gear\n.control\nop\ntran 2u {TL} 0 2u\nwrdata {d}/sp.txt v(drv) v(out) v(bp) v(pi)\n.endc\n.end\n")
        r=subprocess.run(['ngspice','-b',f'{d}/n.cir'],capture_output=True,text=True)
        if 'aborted' not in r.stdout+r.stderr and 'rror' not in r.stdout+r.stderr: break
    else: print(a,i,'ngspice 失敗',(r.stdout+r.stderr)[-600:]); return
    s=np.loadtxt(f'{d}/sp.txt'); res=[]
    for ec,sc in((1,1),(2,3)):
        y=np.interp(e[:,0],s[:,0],s[:,sc]); w=e[:,0]>.02; x=e[w,ec]; y=y[w]; res+= [20*np.log10((x-y).std()/y.std()),y.std(),x.std()]
    print(f"{a:7s} 輸入{A}V {f}Hz  前級誤差 {res[0]:6.1f} dB  喇叭端誤差 {res[3]:6.1f} dB  rms spice {res[4]:.2f}/引擎 {res[5]:.2f} V  B+ {s[-1,5]:.0f}",flush=True)
ThreadPool(os.cpu_count()).map(one,enumerate(CASES))
