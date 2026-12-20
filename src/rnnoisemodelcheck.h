#pragma once
#include <vector>
#include <map>
#include <string>
#include <cstring>
#include <cstdint>
#include <cmath>
// Validate the loader's complete tensor layout before entering third-party code.
inline bool validModernRnnoise(const std::vector<char>& b){
 struct Tensor{unsigned type,size,offset;};std::map<std::string,Tensor> tensors;
 auto u32=[&](size_t at){uint32_t x;std::memcpy(&x,b.data()+at,4);return x;};
 size_t at=0;
 while(at<b.size()){
  if(b.size()-at<64||std::memcmp(b.data()+at,"DNNw",4)||u32(at+4)!=0)return false;
  unsigned type=u32(at+8),size=u32(at+12),block=u32(at+16);
  if(type>3||!size||size>block||block%64||block>b.size()-at-64||b[at+63]!=0)return false;
  std::string name(b.data()+at+20);if(name.empty()||tensors.count(name))return false;
  tensors[name]={type,size,unsigned(at+64)};
  if(type==0){if(size%4)return false;for(unsigned i=0;i<size;i+=4){float x;std::memcpy(&x,b.data()+at+64+i,4);if(!std::isfinite(x))return false;}}
  at+=64+block;
 }
 auto need=[&](const std::string& key,unsigned type,unsigned size){auto i=tensors.find(key);return i!=tensors.end()&&i->second.type==type&&i->second.size==size;};
 if(!need("conv1_weights_float",0,195*128*4)||!need("conv1_bias",0,128*4)||!need("conv2_weights_int8",3,384*384))return false;
 for(const auto& suffix:{"bias","subias","scale"})if(!need(std::string("conv2_")+suffix,0,384*4))return false;
 for(int layer=1;layer<=3;layer++)for(const auto& part:{"input","recurrent"}){
  std::string prefix="gru"+std::to_string(layer)+"_"+part;
  for(const auto& suffix:{"bias","subias","scale"})if(!need(prefix+"_"+suffix,0,1152*4))return false;
  if(std::string(part)=="recurrent"&&!need(prefix+"_weights_diag",0,1152*4))return false;
  auto it=tensors.find(prefix+"_weights_idx");if(it==tensors.end()||it->second.type!=1||it->second.size%4)return false;
  unsigned pos=it->second.offset,end=pos+it->second.size,blocks=0,rows=0;
  while(pos<end){unsigned n=u32(pos);pos+=4;if(n>96||n>(end-pos)/4)return false;for(unsigned j=0;j<n;j++){unsigned index=u32(pos);pos+=4;if(index%4||index>380)return false;}blocks+=n;rows++;}
  if(rows!=144||!need(prefix+"_weights_int8",3,blocks*32))return false;
 }
 return need("dense_out_weights_float",0,1536*32*4)&&need("dense_out_bias",0,32*4)&&need("vad_dense_weights_float",0,1536*4)&&need("vad_dense_bias",0,4);
}
