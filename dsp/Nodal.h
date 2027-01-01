#pragma once
// 通用非線性節點分析求解器（Nodal DK-method，梯形積分 + Newton）。
//   p = D h + E u + K i(p)      ← Newton 解非線性
//   h' = A h + B u + C i,  y = L h + M u + N i
// 建構期可配置記憶體；step()/build() 完全不配置、不上鎖，可在音訊執行緒執行。
#include <vector>
#include <cmath>
#include <cstring>
#include <algorithm>
template <int MAXN, int NS, int NU, int NP, int NY>
class Nodal {
public:
    static constexpr int S = (NS+3)&~3, P = (NP+3)&~3;
    struct R_ { int a,b; double r; };
    struct C_ { int a,b; double c; };
    struct V_ { int a; int u; double k; };          // 節點 a 接地電壓源 = k*u[]
    struct E_ { int a, c; double k; };              // V(a) = k V(c)
    struct P_ { int a,b; };
    std::vector<R_> Rs; std::vector<C_> Cs, Ls; std::vector<V_> Vs; std::vector<E_> Es;
    std::vector<P_> Ps; std::vector<int> Ys;
    int nn = 0;
    int node() { return ++nn; }                     // 0 = 地
    int R(int a,int b,double r){ Rs.push_back({a,b,r}); return (int)Rs.size()-1; }
    void C(int a,int b,double c){ Cs.push_back({a,b,c}); }
    void L(int a,int b,double l){ Ls.push_back({a,b,l}); }
    void V(int a,int u,double k=1){ Vs.push_back({a,u,k}); }
    void E(int a,int c,double k){ Es.push_back({a,c,k}); }
    void port(int a,int b){ Ps.push_back({a,b}); }
    void out(int a){ Ys.push_back(a); }
    bool sizesOk() const { return (int)(Cs.size()+Ls.size())==NS && (int)Ps.size()==NP
        && (int)Ys.size()==NY && nn+(int)(Vs.size()+Es.size())<=MAXN; }

    alignas(32) double h[S]{}, p[P]{}, cur[P]{}, pOld[P]{};
    alignas(32) double A[S][S]{}, B[NU][S]{}, Cc[P][S]{};       // 以「欄」為主
    alignas(32) double D[S][P]{}, Eu[NU][P]{}, K[P][P]{};
    double Lo[NY][S]{}, Mo[NY][NU]{}, No[NY][P]{};

    // be=true：後退尤拉（求直流工作點用）
    bool build(double T, bool be=false) {
        const int n = nn + (int)(Vs.size()+Es.size());
        for (int i=0;i<n;i++) std::memset(G[i],0,sizeof(double)*(size_t)n);
        auto g2=[&](int a,int b,double g){ if(a)G[a-1][a-1]+=g; if(b)G[b-1][b-1]+=g;
            if(a&&b){G[a-1][b-1]-=g;G[b-1][a-1]-=g;} };
        for (auto&r:Rs) g2(r.a,r.b,1.0/r.r);
        int s=0;
        for (auto&c:Cs){ gs[s]=(be?1.0:2.0)*c.c/T; g2(c.a,c.b,gs[s]); s++; }
        for (auto&l:Ls){ gs[s]=(be?1.0:0.5)*T/l.c; g2(l.a,l.b,gs[s]); s++; }
        int row=nn;
        for (auto&v:Vs){ G[row][v.a-1]=1; G[v.a-1][row]=1; row++; }
        for (auto&e:Es){ G[row][e.a-1]=1; G[row][e.c-1]-=e.k; G[e.a-1][row]=1; row++; }
        if(!invert(n)) return false;
        auto z=[&](int a,int b,int r){ return (a?inv[r][a-1]:0.0)-(b?inv[r][b-1]:0.0); };   // 對注入電流的響應
        auto res=[&](int a,int b,auto f){ return (a?f(a-1):0.0)-(b?f(b-1):0.0); };
        const int nc=(int)Cs.size();
        auto el=[&](int i)->const C_&{ return i<nc?Cs[(size_t)i]:Ls[(size_t)(i-nc)]; };
        // 各種激勵對節點電壓的響應
        for (int j=0;j<NS;j++){
            auto&e=el(j); const double sg=j<nc?1.0:-1.0;
            auto f=[&](int r){ return sg*z(e.a,e.b,r); };
            for (int i=0;i<NS;i++){ auto&q=el(i); double v=res(q.a,q.b,f); A[j][i]=upd(i,nc,be)*v + (i==j?self(i,nc,be):0.0); }
            for (int i=0;i<NP;i++) D[j][i]=res(Ps[(size_t)i].a,Ps[(size_t)i].b,f);
            for (int i=0;i<NY;i++) Lo[i][j]=f(Ys[(size_t)i]-1);
        }
        for (int j=0;j<NU;j++){
            auto f=[&](int r){ double v=0; for(size_t m=0;m<Vs.size();m++) if(Vs[m].u==j) v+=Vs[m].k*inv[r][nn+(int)m]; return v; };
            for (int i=0;i<NS;i++){ auto&q=el(i); B[j][i]=upd(i,nc,be)*res(q.a,q.b,f); }
            for (int i=0;i<NP;i++) Eu[j][i]=res(Ps[(size_t)i].a,Ps[(size_t)i].b,f);
            for (int i=0;i<NY;i++) Mo[i][j]=f(Ys[(size_t)i]-1);
        }
        for (int j=0;j<NP;j++){
            auto&e=Ps[(size_t)j];
            auto f=[&](int r){ return -z(e.a,e.b,r); };      // 電流由 a 流向 b
            for (int i=0;i<NS;i++){ auto&q=el(i); Cc[j][i]=upd(i,nc,be)*res(q.a,q.b,f); }
            for (int i=0;i<NP;i++) K[j][i]=res(Ps[(size_t)i].a,Ps[(size_t)i].b,f);
            for (int i=0;i<NY;i++) No[i][j]=f(Ys[(size_t)i]-1);
        }
        return true;
    }
    // 由 BE 直流解轉成梯形積分的狀態：電容 h=g v + i(=0)，電感 h=i
    void dcToTrap(double T, double Tbe) {
        size_t s=0; for (auto&c:Cs){ h[s] = h[s]/(c.c/Tbe)*(2.0*c.c/T); s++; }
    }
    // 非線性 f(p, cur, jac)：jac 為每對埠 2x2（ig,ip 對 vg,vp）；gcol[k]= {gg,gpg,gpp}
    template <class F>
    inline int step(const double* u, double* y, F&& dev, int maxIt, double tol) noexcept {
        alignas(32) double p0[P]{};
        mac(p0,D,h); mac(p0,Eu,u);
        constexpr int NT=NP/2;
        // 以前兩點線性外插當初值，減少迭代次數
        for(int i=0;i<NP;i++){ const double q=p[i]; double d=q-pOld[i]; d=d>1?1:(d<-1?-1:d); pOld[i]=q; p[i]=q+d; }
        alignas(32) double gg[NT], gpg[NT], gpp[NT];
        int it=0;
        for (; it<maxIt; ) {
            dev(p,cur,gg,gpg,gpp); ++it;
            alignas(32) double F_[P];
            for(int i=0;i<P;i++) F_[i]=p0[i]-p[i];
            mac(F_,K,cur);
            // J = I - K Jd（欄為主）
            alignas(32) double J[P][P];
            for(int t=0;t<NT;t++){
                const double a=gg[t], b=gpg[t], c=gpp[t];
                for(int i=0;i<P;i++){ J[2*t][i]=-(K[2*t][i]*a+K[2*t+1][i]*b); J[2*t+1][i]=-K[2*t+1][i]*c; }
                J[2*t][2*t]+=1; J[2*t+1][2*t+1]+=1;
            }
            solve(J,F_);
            // 各埠獨立限幅（類 SPICE pnjlim）：只限制「往導通方向」的柵壓躍升；
            // 迭代拖長時加阻尼，打破在折點兩側來回跳動的循環
            const double damp = it<8 ? 1.0 : 0.6;
            for(int t=0;t<NT;t++){
                const double hi=std::max(p[2*t],gridKnee)+gridStep-p[2*t];
                if(F_[2*t]>hi) F_[2*t]=hi;
                const double lo=(p[2*t+1]>plateKnee?plateKnee*0.5:p[2*t+1]-20.0)-p[2*t+1];   // 屏壓不要一步跨過 0V 折點
                if(F_[2*t+1]<lo) F_[2*t+1]=lo;
            }
            double mx=0; for(int i=0;i<NP;i++){ const double a=std::fabs(F_[i])*wt[i]; mx=a>mx?a:mx; }
            for(int i=0;i<NP;i++) p[i]+=damp*F_[i];
            // 步長已很小：用同一份 Jacobian 線性更新電流即可（誤差為步長平方級），省一次真空管運算
            if(mx<tol){ for(int t=0;t<NT;t++){ const double a=F_[2*t], b=F_[2*t+1];
                cur[2*t]+=gg[t]*a; cur[2*t+1]+=gpg[t]*a+gpp[t]*b; } break; }
        }
        for (int k=0;k<NY;k++){ double v=0; for(int j=0;j<NS;j++) v+=Lo[k][j]*h[j];
            for(int j=0;j<NU;j++) v+=Mo[k][j]*u[j]; for(int j=0;j<NP;j++) v+=No[k][j]*cur[j]; y[k]=v; }
        alignas(32) double hn[S]{};
        mac(hn,A,h); mac(hn,B,u); mac(hn,Cc,cur);
        std::memcpy(h,hn,sizeof h);
        return it;
    }
    double gridStep = 2.0, gridKnee = -2.0, plateKnee = 20.0;
    double wt[P];   // 各埠步長換算成等效三極管柵壓的權重（屏壓影響只有柵壓的 1/mu）
    Nodal(){ for(int i=0;i<P;i++) wt[i]=(i&1)?0.02:1.0; }
private:
    // y += M x（M 以欄儲存）。每 8 列為一塊，累加值留在暫存器，避免反覆存取記憶體
    template <size_t NC,size_t NR>
    static inline void mac(double* __restrict y,const double (&M)[NC][NR],const double* __restrict x) noexcept {
        // 補齊用的欄全為 0，略過
        constexpr int nc = NC==(size_t)S ? NS : (NC==(size_t)P ? NP : (int)NC);
        size_t r=0;
        for(;r+8<=NR;r+=8) tile<8>(y+r,M,x,r,nc);
        for(;r<NR;r+=4) tile<4>(y+r,M,x,r,nc);
    }
    template <int W,size_t NC,size_t NR>
    static inline void tile(double* __restrict y,const double (&M)[NC][NR],const double* __restrict x,size_t r,int nc) noexcept {
        double a[W]; for(int k=0;k<W;k++) a[k]=y[k];
        for(int j=0;j<nc;j++){ const double v=x[j]; const double* m=M[j]+r; for(int k=0;k<W;k++) a[k]+=m[k]*v; }
        for(int k=0;k<W;k++) y[k]=a[k];
    }
    double G[MAXN][MAXN]{}, inv[MAXN][MAXN]{}, gs[NS]{};
    double upd(int i,int,bool be) const { return be ? gs[i] : 2.0*gs[i]; }
    static double self(int i,int nc,bool be) { return i<nc ? (be?0.0:-1.0) : 1.0; }
    bool invert(int n) noexcept {
        for(int i=0;i<n;i++) for(int j=0;j<n;j++) inv[i][j]=(i==j);
        for(int c=0;c<n;c++){
            int pv=c; double best=std::fabs(G[c][c]);
            for(int r=c+1;r<n;r++) if(std::fabs(G[r][c])>best){best=std::fabs(G[r][c]);pv=r;}
            if(best<1e-30) return false;
            if(pv!=c) for(int j=0;j<n;j++){ std::swap(G[c][j],G[pv][j]); std::swap(inv[c][j],inv[pv][j]); }
            const double d=1.0/G[c][c];
            for(int j=0;j<n;j++){ G[c][j]*=d; inv[c][j]*=d; }
            for(int r=0;r<n;r++) if(r!=c){ const double f=G[r][c]; if(f==0.0) continue;
                for(int j=c;j<n;j++) G[r][j]-=f*G[c][j];
                for(int j=0;j<n;j++) inv[r][j]-=f*inv[c][j]; }
        }
        return true;
    }
    static inline void solve(double (&J)[P][P], double* b) noexcept {
        for(int c=0;c<NP;c++){
            // J = I - K·g，對角線恆 ≥ 1 量級，不需選主元；偶發的捨入誤差由下一次 Newton 修正
            const double d=1.0/(J[c][c]!=0.0?J[c][c]:1e-30);
            alignas(32) double f[P];
            for(int r=0;r<P;r++) f[r]= r>c ? J[c][r]*d : 0.0;
            for(int j=c+1;j<NP;j++){ const double x=J[j][c]; for(int r=0;r<P;r++) J[j][r]-=f[r]*x; }
            const double x=b[c]; for(int r=0;r<P;r++) b[r]-=f[r]*x;
        }
        for(int c=NP-1;c>=0;c--){ b[c]/=J[c][c]; const double x=b[c]; for(int r=0;r<c;r++) b[r]-=J[c][r]*x; }
    }
};
