#include "vitriol_dsp.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
using namespace vitriol;
int main(int argc,char**argv){if(argc<5)return 2;Synth s;if(!s.loadResourceBank(argv[1])||!s.loadWaveEditBank(argv[2]))return 3;
 std::ifstream in(argv[3]);std::ofstream o(argv[4]);o<<"program,rate,peak,peak_dbfs,finite,remaining_voices\n";
 std::string line;int tested=0,fail=0;
 const int notes[]={48,52,55,59,60,64,67,71,72,76,79,83};
 while(std::getline(in,line)){
  std::istringstream ss(line);int idx;ss>>idx;
  if(idx%8)continue;
  std::vector<std::pair<unsigned,double>> params;unsigned id;double value;
  while(ss>>id>>value)params.push_back({id,value});
  for(int rate:{48000,88200}){
   s.prepare(rate);for(auto [key,v]:params)if(!s.setParam(key,v)){std::cerr<<"bad id "<<key;return 4;}
   s.setParam(6020,0);
   for(int j=0;j<12;j++)s.noteOn(notes[j],.72,j%4,3000+j);
   double peak=0;bool finite=true;float a[128]{},b[128]{};
   for(int t=0;t<rate/2;t+=128){std::fill(a,a+128,0);std::fill(b,b+128,0);s.process(a,b,128);for(int j=0;j<128;j++){finite&=std::isfinite(a[j])&&std::isfinite(b[j]);peak=std::max({peak,double(std::abs(a[j])),double(std::abs(b[j]))});}}
   for(int j=0;j<12;j++)s.noteOff(notes[j],j%4,3000+j);
   s.allSoundOff();
   for(int t=0;t<1024;t+=128){std::fill(a,a+128,0);std::fill(b,b+128,0);s.process(a,b,128);}
   int voices=s.activeVoices();o<<idx<<","<<rate<<","<<peak<<","<<20*std::log10(std::max(1e-8,peak))<<","<<int(finite)<<","<<voices<<"\n";
   if(!finite||voices)fail++;
   tested++;
  }
 }
 std::cout<<"Chord test "<<tested<<" cases, nonfinite/stuck "<<fail<<"\n";return fail?1:0;
}
