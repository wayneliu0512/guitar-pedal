#pragma once
// 小型電路求解器：電阻、電容、運算放大器（含頻寬與電源飽和）、二極體。梯形積分 + Newton。
// add*() 與 finish() 只在建構期使用；build()/step() 不配置記憶體，可在音訊執行緒執行。
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
class Circuit {
public:
    static constexpr int MN=26, MC=14, MP=4;
    struct Res{int a,b;double r;}; struct Cap{int a,b;double c;}; struct Op{int p,m,x,o;};
    struct Port{int a,b;int kind;double n1,n2;};            // kind 0：反向並聯二極體（兩向各 n1/n2 顆串聯）；1：運放電源飽和
    std::vector<Res> R; std::vector<Cap> C; std::vector<Op> O; std::vector<Port> P; int nodes=1, outNode=0;   // 節點 1 = 輸入電壓源
    static constexpr double Is=2.52e-9, nVt=1.752*0.02585;  // 1N914
    static constexpr double rail=3.5, soft=.04, Gc=.05, gm=5.65e-4, Cx=30e-12, Rx=2e8;  // JRC4558 級：GBW 3 MHz、9 V 供電擺幅約 ±3.5 V
    int node(){ return ++nodes; }
    int addR(int a,int b,double r){ R.push_back({a,b,r}); return (int)R.size()-1; }
    void addC(int a,int b,double c){ C.push_back({a,b,c}); }
    void addDiodes(int a,int b,double n1=1,double n2=1){ P.push_back({a,b,0,n1,n2}); }
    int addOp(int p,int m){ const int x=node(),o=node(); O.push_back({p,m,x,o}); R.push_back({x,0,Rx}); C.push_back({x,0,Cx}); P.push_back({x,0,1,0,0}); return o; }
    void finish(int out){ outNode=out; }
    bool sizesOk() const { return nodes+1+(int)O.size()<=MN&&(int)C.size()<=MC&&(int)P.size()<=MP; }
    bool build(double T) noexcept {
        const int n=nodes+1+(int)O.size(), nc=(int)C.size(), np=(int)P.size();
        for(auto&r:G) for(double&v:r) v=0;
        auto g2=[&](int a,int b,double g){ if(a)G[a-1][a-1]+=g; if(b)G[b-1][b-1]+=g; if(a&&b){G[a-1][b-1]-=g;G[b-1][a-1]-=g;} };
        for(auto&r:R) g2(r.a,r.b,1/r.r);
        for(int i=0;i<nc;i++){ gc[i]=2*C[(size_t)i].c/T; g2(C[(size_t)i].a,C[(size_t)i].b,gc[i]); }
        int row=nodes; G[row][0]=G[0][row]=1; row++;
        for(auto&o:O){ if(o.p)G[o.x-1][o.p-1]-=gm; if(o.m)G[o.x-1][o.m-1]+=gm; G[row][o.o-1]=1; G[row][o.x-1]=-1; G[o.o-1][row]=1; row++; }
        if(!invert(n)) return false;
        auto d=[&](int a,int b,auto f){ return (a?f(a-1):0.)-(b?f(b-1):0.); };
        auto fill=[&](auto f,double*toC,double*toP,double&toY){ for(int i=0;i<nc;i++) toC[i]=d(C[(size_t)i].a,C[(size_t)i].b,f); for(int i=0;i<np;i++) toP[i]=d(P[(size_t)i].a,P[(size_t)i].b,f); toY=f(outNode-1); };
        for(int j=0;j<nc;j++){ const auto&c=C[(size_t)j]; fill([&](int r){ return (c.a?I[r][c.a-1]:0.)-(c.b?I[r][c.b-1]:0.); },CC[j],CP[j],CY[j]); }
        for(int j=0;j<np;j++){ const auto&c=P[(size_t)j]; fill([&](int r){ return (c.b?I[r][c.b-1]:0.)-(c.a?I[r][c.a-1]:0.); },PC[j],PP[j],PY[j]); }
        fill([&](int r){ return I[r][nodes]; },UC,UP,UY); return true;
    }
    void reset() noexcept { for(double&v:h)v=0; for(double&v:p)v=0; for(double&v:po)v=0; }
    double step(double u) noexcept {
        const int nc=(int)C.size(), np=(int)P.size(); double p0[MP],cur[MP]{},g[MP]{};
        for(int i=0;i<np;i++){ double s=UP[i]*u; for(int j=0;j<nc;j++) s+=CP[j][i]*h[j]; p0[i]=s; const double q=p[i]; p[i]+=std::clamp(q-po[i],-.05,.05); po[i]=q; }
        int it=0; for(;it<60;it++){
            double F[MP],J[MP][MP]; for(int i=0;i<np;i++) dev(P[(size_t)i],p[i],cur[i],g[i]);
            for(int i=0;i<np;i++){ F[i]=p0[i]-p[i]; for(int j=0;j<np;j++){ F[i]+=PP[j][i]*cur[j]; J[i][j]=(i==j)-PP[j][i]*g[j]; } }
            solve(J,F,np); double mx=0;
            for(int i=0;i<np;i++){ const auto&q=P[(size_t)i]; const double knee=q.kind?rail-.1:.45, st=q.kind?.1:.08, a=std::fabs(p[i]), lim=std::max(knee,a)+st; // 只限制往導通方向的躍升
                const double nv=std::clamp(p[i]+F[i],-lim,lim); mx=std::max(mx,std::fabs(nv-p[i])); p[i]=nv; }
            if(mx<1e-6) break; }
        iters=std::max(iters,it);
        for(int i=0;i<np;i++) dev(P[(size_t)i],p[i],cur[i],g[i]);
        double y=UY*u; for(int j=0;j<nc;j++) y+=CY[j]*h[j]; for(int j=0;j<np;j++) y+=PY[j]*cur[j];
        double v[MC]; for(int i=0;i<nc;i++){ double s=UC[i]*u; for(int j=0;j<nc;j++) s+=CC[j][i]*h[j]; for(int j=0;j<np;j++) s+=PC[j][i]*cur[j]; v[i]=s; }
        for(int i=0;i<nc;i++) h[i]=2*gc[i]*v[i]-h[i];
        return y;
    }
    int iters=0;
    std::string spice() const { // 輸出同一電路的 ngspice 網表，用來交叉驗證
        std::string s; char b[400]; int k=0; for(auto&r:R){ std::snprintf(b,400,"R%d %d %d %.9g\n",k++,r.a,r.b,r.r); s+=b; } for(auto&c:C){ std::snprintf(b,400,"C%d %d %d %.9g\n",k++,c.a,c.b,c.c); s+=b; }
        for(auto&o:O){ std::snprintf(b,400,"G%d 0 %d %d %d %.9g\nE%d %d 0 %d 0 1\n",k,o.x,o.p,o.m,gm,k,o.o,o.x); k++; s+=b; }
        for(auto&q:P){ if(q.kind) std::snprintf(b,400,"B%d %d 0 I=%g*%g*(ln(1+exp((V(%d)-%g)/%g))-ln(1+exp((-V(%d)-%g)/%g)))\n",k++,q.a,Gc,soft,q.a,rail,soft,q.a,rail,soft);
            else { std::snprintf(b,400,"B%d %d %d I=%g*(exp(V(%d,%d)/%.9g)-exp(-V(%d,%d)/%.9g))\n",k++,q.a,q.b,Is,q.a,q.b,nVt*q.n1,q.a,q.b,nVt*q.n2); }
            s+=b; }
        std::string t; for(size_t i=0;i<s.size();i++) t+=s[i]; size_t z; while((z=t.find(",0)"))!=std::string::npos) t.replace(z,3,")"); return t; }
private:
    double G[MN][MN]{},I[MN][MN]{},gc[MC]{},h[MC]{},p[MP]{},po[MP]{};
    double CC[MC][MC]{},CP[MC][MP]{},CY[MC]{},PC[MP][MC]{},PP[MP][MP]{},PY[MP]{},UC[MC]{},UP[MP]{},UY=0;
    static void dev(const Port&q,double v,double&i,double&g) noexcept {
        if(q.kind){ auto sp=[](double x,double&d){ if(x>35){d=1;return x;} const double e=std::exp(x); d=e/(1+e); return std::log1p(e); }; double a,b; const double y=sp((v-rail)/soft,a), z=sp((-v-rail)/soft,b); i=Gc*soft*(y-z); g=Gc*(a+b); return; }
        const double k1=1/(nVt*q.n1),k2=1/(nVt*q.n2),e1=std::exp(std::min(60.,v*k1)),e2=std::exp(std::min(60.,-v*k2)); i=Is*(e1-e2); g=Is*(e1*k1+e2*k2); }
    static void solve(double(&J)[MP][MP],double*b,int n) noexcept {
        for(int c=0;c<n;c++){ int pv=c; for(int r=c+1;r<n;r++) if(std::fabs(J[r][c])>std::fabs(J[pv][c])) pv=r; if(pv!=c){ for(int k=0;k<n;k++) std::swap(J[c][k],J[pv][k]); std::swap(b[c],b[pv]); }
            const double d=1/(J[c][c]!=0?J[c][c]:1e-30); for(int r=c+1;r<n;r++){ const double f=J[r][c]*d; for(int k=c;k<n;k++) J[r][k]-=f*J[c][k]; b[r]-=f*b[c]; } }
        for(int r=n-1;r>=0;r--){ for(int k=r+1;k<n;k++) b[r]-=J[r][k]*b[k]; b[r]/=(J[r][r]!=0?J[r][r]:1e-30); } }
    bool invert(int n) noexcept {
        for(int i=0;i<n;i++) for(int j=0;j<n;j++) I[i][j]=i==j;
        for(int c=0;c<n;c++){ int pv=c; for(int r=c+1;r<n;r++) if(std::fabs(G[r][c])>std::fabs(G[pv][c])) pv=r; if(std::fabs(G[pv][c])<1e-25) return false;
            if(pv!=c) for(int k=0;k<n;k++){ std::swap(G[c][k],G[pv][k]); std::swap(I[c][k],I[pv][k]); }
            const double d=1/G[c][c]; for(int k=0;k<n;k++){ G[c][k]*=d; I[c][k]*=d; }
            for(int r=0;r<n;r++) if(r!=c&&G[r][c]!=0){ const double f=G[r][c]; for(int k=0;k<n;k++){ G[r][k]-=f*G[c][k]; I[r][k]-=f*I[c][k]; } } }
        return true; }
};
