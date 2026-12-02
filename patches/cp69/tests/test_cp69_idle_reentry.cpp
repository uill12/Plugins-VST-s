// CP69R1 regression: DAW idle/reentry, 12-voice MIDI ownership, high rates,
// low ASIO blocks and delay-time automation. Native-only, not a host test.
#include "vitriol_dsp.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace vitriol;

struct Meter {double maxPeak=0., energy=0.;int frames=0;bool finite=true;};
static void set(Synth& s,unsigned id,double val){
 if(!s.setParam(id,val)){std::cerr<<"Unregistered parameter "<<id<<'\n';std::exit(2);}
}
static Meter render(Synth& s,int rate,int block,double seconds){
 std::vector<float> l(size_t(block),0.f),r(size_t(block),0.f);
 int samples=int(seconds*rate);Meter m;
 for(int i=0;i<samples;i+=block){
  std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);
  s.process(l.data(),r.data(),block);
  for(int j=0;j<std::min(block,samples-i);++j){
   double a=l[size_t(j)],b=r[size_t(j)];
   m.finite &= std::isfinite(a)&&std::isfinite(b);
   m.maxPeak=std::max({m.maxPeak,std::abs(a),std::abs(b)});
   m.energy+=.5*(a*a+b*b);++m.frames;
  }
 }
 return m;
}
static bool check(const Meter& m,const char* stage,int sr,int block){
 bool ok=m.finite&&std::isfinite(m.energy)&&m.maxPeak<1.5;
 if(!ok)std::cerr<<"FAILED "<<stage<<" sr="<<sr<<" block="<<block
  <<" peak="<<m.maxPeak<<" finite="<<m.finite<<'\n';
 return ok;
}
int main(){
 constexpr std::array<int,12> pitches{48,52,55,59,60,64,67,71,72,76,79,83};
 int total=0,failed=0;
 for(int sr:{44100,48000,88200,96000})for(int block:{32,256}){
  Synth s;s.prepare(sr);
  for(int e=1;e<4;e++)set(s,1001+32*e,0);
  set(s,1000,0);set(s,1001,1);set(s,1002,75);set(s,1006,27);
  set(s,3100,.002);set(s,3101,.15);set(s,3102,8);set(s,3103,.10);
  set(s,6020,0); // MIDI ownership test; arp off
  set(s,5001,0);set(s,5005,0);set(s,5007,0);
  set(s,5002,27);set(s,5003,1);set(s,5008,.115);set(s,5009,32);
  set(s,5013,57);set(s,5014,6.2);set(s,5015,60);
  bool ok=true;
  ok &= check(render(s,sr,block,1.25),"idle_before_input",sr,block);
  for(size_t n=0;n<pitches.size();n++)s.noteOn(pitches[n],.66,int(n%4),3000+int(n));
  Meter chord=render(s,sr,block,.18);
  ok &= check(chord,"12_voice_chord",sr,block);
  ok &= chord.energy/double(std::max(1,chord.frames))>1e-11;
  set(s,5008,.42);
  for(size_t n=0;n<pitches.size();n++)s.noteOff(pitches[n],int(n%4),3000+int(n));
  ok &= check(render(s,sr,block,.86),"delay_automation_release",sr,block);
  if(s.activeVoices()!=0){
   std::cerr<<"HELD VOICES sr="<<sr<<" block="<<block
    <<" count="<<s.activeVoices()<<'\n';ok=false;
  }
  ok &= check(render(s,sr,block,1.35),"idle_reentry_gap",sr,block);
  s.noteOn(64,.80,0,5001);
  Meter m=render(s,sr,block,.055);
  ok &= check(m,"first_note_after_idle",sr,block);
  double rms=std::sqrt(m.energy/double(std::max(1,m.frames)));
  if(rms<1e-6){std::cerr<<"MISSING ONSET sr="<<sr<<" block="<<block
    <<" rms="<<rms<<'\n';ok=false;}
  s.noteOff(64,0,5001);
  ok &= check(render(s,sr,block,.95),"reentry_release",sr,block);
  if(s.activeVoices()!=0){
   std::cerr<<"REENTRY NOTE STUCK sr="<<sr<<" block="<<block<<'\n';ok=false;
  }
  s.allSoundOff();
  ok &= check(render(s,sr,block,.02),"panic_and_fx_reset",sr,block);
  if(s.activeVoices()!=0)ok=false;
  std::cout<<"CP69R1 sr="<<sr<<" block="<<block<<" chord_peak="<<chord.maxPeak
   <<" reentry_rms="<<rms<<" voices="<<s.activeVoices()<<" pass="<<ok<<'\n';
  ++total;failed+=!ok;
 }
 std::cout<<"CP69R1 native idle/reentry: "<<total<<" cases, "<<failed<<" failed\n";
 return failed?1:0;
}