// 用法：render 款式 fs amp freq seconds gain bass mid treble master presence（輸出時間、前級輸出、喇叭電壓，供 ngspice 對照）
#include "../dsp/Amps.h"
#include <cstdio>
#include <cstdlib>
#include <string>
template<class A> int run(double* a){ auto h=std::make_unique<A>(); amp::Knobs k{a[4],a[5],a[6],a[7],a[8],a[9]}; if(!h->prepare(a[0],k)) return 2;
 int N=(int)(a[0]*a[3]); for(int n=0;n<N;n++){ double t=(n+1)/a[0]; double y=h->process(a[1]*std::sin(2*M_PI*a[2]*t)); printf("%.9g %.9g %.9g\n",t,h->drv,y);} return 0; }
int main(int c,char**v){ if(c<12) return 1; double a[10]; for(int i=0;i<10;i++) a[i]=atof(v[i+2]); const std::string n=v[1];
 return n=="jcm800"?run<amp::Jcm800>(a):n=="deluxe"?run<amp::Deluxe>(a):n=="ac30"?run<amp::AC30>(a):run<amp::Recto>(a); }
