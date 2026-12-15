#include <algorithm>
#include <cstdio>
#include "../mux.h"
static Bytes rd(const char*f){FILE*h=fopen(f,"rb");Bytes b;int c;while((c=fgetc(h))!=EOF)b.push_back(c);fclose(h);return b;}
int main(int c,char**v){bool hv=v[1][0]=='5';Bytes e=rd(v[2]),ad=rd(v[3]);std::vector<Pkt>pk;auto cur=std::make_shared<Bytes>();bool vcl=false,key=false;
 auto fl=[&]{if(vcl){pk.push_back({cur,(int64_t)(pk.size()*10000000/60),key});cur=std::make_shared<Bytes>();vcl=key=false;}};
 for(auto&n:mux::split(e.data(),e.size())){int t=mux::type(n,hv);bool isv=hv?t<32:(t>=1&&t<=5);bool first=hv?(n.p[2]&0x80):(n.p[1]&0x80);if((isv&&first&&vcl)||(!isv&&vcl))fl();
  const uint8_t sc[4]={0,0,0,1};cur->insert(cur->end(),sc,sc+4);cur->insert(cur->end(),n.p,n.p+n.n);if(isv){vcl=true;if(hv?(t>=16&&t<=21):t==5)key=true;}}fl();
 AacTrack a;a.asc={0x11,0x90};for(size_t i=0;i+7<ad.size();){size_t n=(ad[i+3]&3)<<11|ad[i+4]<<3|ad[i+5]>>5;a.frames.emplace_back(ad.begin()+i+7,ad.begin()+i+n);i+=n;}
 auto o=mux::write(pk,{},640,360,hv,{a,a,a});FILE*h=fopen(v[4],"wb");fwrite(o.data(),1,o.size(),h);fclose(h);printf("%zu pkts %zu bytes\n",pk.size(),o.size());}
