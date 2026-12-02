#include "vitriol_dsp.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>
using namespace vitriol;
struct Result {std::vector<float> l,r; double peak=0;};
Result render(double sr, double bounce, bool delay){
 auto s=std::make_unique<Synth>();s->prepare(sr);
 auto set=[&](unsigned id,double v){if(!s->setParam(id,v)){std::cerr<<"BAD PARAM "<<id<<"\n";std::exit(6);}};
 for(int e=1;e<4;e++)set(1001+32*e,0);
 set(1000,0);set(1001,1);set(1002,75);set(1006,27);
 set(3100,.002);set(3101,.23);set(3102,5);set(3103,.22);
 set(5001,0);set(5005,0);set(5007,0);
 set(5002,delay?75:0);set(5003,delay?1:0);set(5008,.085);set(5009,48);
 set(5013,bounce);set(5014,6.2);set(5015,58);
 s->noteOn(60,.8,0,46);
 Result out;int frames=int(sr*.52);out.l.reserve(frames);out.r.reserve(frames);
 for(int block=0;block<frames;block+=64){
  float l[64]{},r[64]{};
  if(block>int(sr*.23)&&block-64<=int(sr*.23))s->noteOff(60,0,46);
  s->process(l,r,64);
  for(int j=0;j<64;j++){
   if(block+j>=frames)break;
   if(!std::isfinite(l[j])||!std::isfinite(r[j])){std::cerr<<"NAN\n";std::exit(7);}
   out.peak=std::max({out.peak,double(std::abs(l[j])),double(std::abs(r[j]))});
   out.l.push_back(l[j]);out.r.push_back(r[j]);
  }
 }
 if(out.peak>=1.5){std::cerr<<"PEAK "<<out.peak<<"\n";std::exit(8);}
 s->allSoundOff();if(s->activeVoices()!=0){std::cerr<<"STUCK VOICES\n";std::exit(9);}
 return out;
}
double diff(const Result& a,const Result& b,double sr,double from,double to){
 int x=int(sr*from),y=std::min(int(sr*to),int(a.l.size()));double e=0,ref=0;
 for(int i=x;i<y;i++){const double d=a.l[i]-b.l[i];e+=d*d;ref+=a.l[i]*a.l[i];}
 return std::sqrt(e/std::max(ref,1e-15));
}
int main(){for(double sr:{44100.,48000.,88200.,96000.}){
 auto plain=render(sr,0,false);auto bounce=render(sr,72,false);auto delay=render(sr,0,true);
 auto b=diff(plain,bounce,sr,.015,.30);auto d=diff(plain,delay,sr,.11,.39);
 std::cout<<"rate "<<sr<<" bounce_diff="<<b<<" delay_diff="<<d<<" peaks "<<plain.peak<<","<<bounce.peak<<","<<delay.peak<<"\n";
 if(!(b>.02&&d>.01))return 10;
 }return 0;}
