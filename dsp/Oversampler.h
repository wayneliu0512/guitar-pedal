#pragma once
// 極低延遲 2^N 倍超取樣：多相 IIR 全通半頻帶濾波器（橢圓設計）。
// 相較線性相位 FIR，延遲只有幾個取樣點；相位偏移集中在 20 kHz 附近，聽不出來。
#include <cmath>
#include <vector>
class HalfBand {
public:
    void design(int n,double tbw){ // tbw：轉換帶寬（相對高取樣率）
        nc=n; double k=std::tan((1-tbw*2)*M_PI/4); k*=k;
        const double kk=std::pow(1-k*k,.25), e=.5*(1-kk)/(1+kk), e4=e*e*e*e;
        const double q=e*(1+e4*(2+e4*(15+150*e4))); const int ord=2*n+1;
        for(int i=0;i<n;i++){ const int c=i+1; double num=0,den=.5; int sg=1;
            for(int j=0;j<12;j++){ num+=sg*std::pow(q,j*(j+1))*std::sin((2*j+1)*c*M_PI/ord); sg=-sg; }
            sg=-1; for(int j=1;j<12;j++){ den+=sg*std::pow(q,j*j)*std::cos(2*j*c*M_PI/ord); sg=-sg; }
            double w=num*std::pow(q,.25)/den; w*=w; const double x=std::sqrt((1-w*k)*(1-w/k))/(1+w);
            a[i]=(1-x)/(1+x); }
        reset();
    }
    void reset(){ for(auto&v:x)v=0; for(auto&v:y)v=0; }
    inline void up(double in,double&o0,double&o1) noexcept { double p=in,q=in; run(p,q); o0=p; o1=q; }
    inline double down(double i0,double i1) noexcept { double p=i1,q=i0; run(p,q); return .5*(p+q); }
private:
    static constexpr int M=12; int nc=0; double a[M]{},x[M]{},y[M]{};
    inline void run(double&p,double&q) noexcept {
        for(int i=0;i<nc;i++){ double&s=(i&1)?q:p; const double t=(s-y[i])*a[i]+x[i]; x[i]=s; y[i]=t; s=t; }
    }
};
class Oversampler {
public:
    int stages=2;
    void prepare(double fs,int st){ stages=st; double r=fs; for(int i=0;i<st;i++){ r*=2;
        const double tb=std::min(.45,std::max(.02,.5-2*20000.0/r)); const int n=i==0?(fs<64000?10:6):(i==1?4:3);
        u[i].design(n,tb*.999); d[i].design(n,tb*.999); } }
    void reset(){ for(auto&h:u)h.reset(); for(auto&h:d)h.reset(); }
    template<class F> inline double process(double in,F&&f) noexcept { return rec(0,in,f); }
private:
    HalfBand u[4],d[4];
    template<class F> inline double rec(int s,double in,F&f) noexcept {
        if(s==stages) return f(in);
        double a,b; u[s].up(in,a,b); const double p=rec(s+1,a,f), q=rec(s+1,b,f); return d[s].down(p,q);
    }
};
