#include "vitriol_dsp.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>
#include <string>
#include <stdexcept>
using namespace vitriol;
int main(int argc,char**argv){
 if(argc<5){std::cerr<<"Usage: test_cp67_dsp <pcm.vtrb> <wave.albw> <paramfile.tsv> <report.csv>\n";return 2;}
 try{
 Synth s;
 if(!s.loadResourceBank(argv[1])||!s.loadWaveEditBank(argv[2]))throw std::runtime_error("Resource bank rejected by native DSP");
 std::ifstream in(argv[3]); if(!in)throw std::runtime_error("No parameters TSV");
 std::ofstream out(argv[4]);out<<"program,rate,finite,peak,rms,note_on_rms,note_release_rms,active_voices_end\n";
 std::string line;int tested=0,failed=0;
 while(std::getline(in,line)){
  if(line.empty())continue;
  std::istringstream is(line);int idx;is>>idx;
  std::vector<std::pair<unsigned,double>> params;unsigned id;double value;
  while(is>>id>>value)params.emplace_back(id,value);
  const double rates[]={44100.,48000.,88200.,96000.};
  for(double rate:rates){
   if(idx%8!=0 && rate!=48000.)continue; // broad 192 @ 48k, 24 @ 4 rates
   s.prepare(rate);
   s.allSoundOff();
   for(const auto& p:params) if(!s.setParam(p.first,p.second))throw std::runtime_error("Unregistered param "+std::to_string(p.first)+" on program "+std::to_string(idx));
   s.setParam(6020,0);
   s.noteOn(60,.75,0,idx+2000);
   const int block=128;
   const int ns=std::max(256,int(rate*.09));
   double energy=0,peak=0,onenergy=0,offenergy=0;
   bool finite=true;
   std::vector<float> l(block),r(block);
   for(int i=0;i<ns;i+=block){
    std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);
    s.process(l.data(),r.data(),block);
    for(int j=0;j<block;j++){
     double a=l[j],b=r[j];finite&=std::isfinite(a)&&std::isfinite(b);
     peak=std::max({peak,std::abs(a),std::abs(b)});
     energy+=(a*a+b*b)/2;onenergy+=(a*a+b*b)/2;
    }
   }
   s.noteOff(60,0,idx+2000);
   for(int i=0;i<int(rate*.33);i+=block){
    std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);
    s.process(l.data(),r.data(),block);
    for(int j=0;j<block;j++){double a=l[j],b=r[j];finite&=std::isfinite(a)&&std::isfinite(b);peak=std::max({peak,std::abs(a),std::abs(b)});energy+=(a*a+b*b)/2;offenergy+=(a*a+b*b)/2;}
   }
   s.allSoundOff();
   for(int i=0;i<8;i++){std::fill(l.begin(),l.end(),0.f);std::fill(r.begin(),r.end(),0.f);s.process(l.data(),r.data(),block);}
   const int voices=s.activeVoices();
   const double rms=sqrt(energy/std::max(1.,ns+rate*.33));
   const double onr=sqrt(onenergy/std::max(1,ns));
   const double offr=sqrt(offenergy/std::max(1.,rate*.33));
   const bool ok=finite&&std::isfinite(rms)&&peak<10.0&&voices==0;
   out<<idx<<","<<rate<<","<<int(finite)<<","<<peak<<","<<rms<<","<<onr<<","<<offr<<","<<voices<<"\n";
   if(!ok){std::cerr<<"FAIL "<<idx<<" "<<rate<<" peak "<<peak<<" voices "<<voices<<"\n";failed++;}
   tested++;
  }
 }
 std::cout<<"CP67 native DSP + SUBSTITUTE material test: "<<tested<<" cases "<<failed<<" fails\n";
 return failed?1:0;
 }catch(const std::exception& e){std::cerr<<"ERROR "<<e.what()<<"\n";return 3;}
}
