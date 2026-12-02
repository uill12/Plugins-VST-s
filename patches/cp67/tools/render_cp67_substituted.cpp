#include "vitriol_dsp.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <filesystem>
using namespace vitriol;
void wav(const std::string& path,const std::vector<int16_t>& d, uint32_t rate){
 std::ofstream f(path,std::ios::binary);uint32_t payload=uint32_t(d.size()*2), riff=36+payload;
 uint16_t channels=2,fmt=1,bits=16,align=4;uint32_t br=rate*4;
 f.write("RIFF",4);f.write((char*)&riff,4);f.write("WAVEfmt ",8);uint32_t fs=16;f.write((char*)&fs,4);
 f.write((char*)&fmt,2);f.write((char*)&channels,2);f.write((char*)&rate,4);f.write((char*)&br,4);f.write((char*)&align,2);f.write((char*)&bits,2);
 f.write("data",4);f.write((char*)&payload,4);f.write((char*)d.data(),payload);
}
int main(int argc,char**argv){
 if(argc<5){std::cerr<<"pcm bank, wave bank, preset TSV, output dir\n";return 2;}
 Synth s; if(!s.loadResourceBank(argv[1])||!s.loadWaveEditBank(argv[2])){std::cerr<<"resource load fails\n";return 3;}
 std::ifstream in(argv[3]);std::string line;int count=0;
 std::filesystem::create_directories(argv[4]);
 constexpr int rate=48000,block=128;
 while(std::getline(in,line)){
  if(line.empty())continue;
  std::istringstream is(line);int idx;is>>idx;
  s.prepare(rate);
  unsigned id;double value;while(is>>id>>value){if(!s.setParam(id,value)){std::cerr<<"invalid param "<<id<<"\n";return 4;}}
  s.setParam(6020,0);
  s.noteOn(60,.75,0,idx+2000);
  std::vector<int16_t> pcm;const int frames=rate*7/10;pcm.reserve(frames*2);
  std::array<float,block> l{},r{};
  for(int p=0;p<frames;p+=block){
   if(p>=rate*35/100 && p<rate*35/100+block)s.noteOff(60,0,idx+2000);
   l.fill(0.f);r.fill(0.f);s.process(l.data(),r.data(),block);
   for(int j=0;j<std::min(block,frames-p);j++){
    pcm.push_back(int16_t(std::lround(std::clamp(l[j],-1.f,1.f)*32767.f)));
    pcm.push_back(int16_t(std::lround(std::clamp(r[j],-1.f,1.f)*32767.f)));
   }
  }
  s.allSoundOff();
  char n[16];std::snprintf(n,sizeof(n),"%03d.wav",idx);
  wav(std::string(argv[4])+"/"+n,pcm,rate);
  ++count;
 }
 std::cout<<"Rendered "<<count<<" CP67 DSP 0.7s audition WAVs with substitute material bank\n";
 return count==192?0:5;
}
