#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <array>
#include <fstream>
#include <filesystem>
#include <cmath>
#include <algorithm>
#include "../external/flac-1.5.0/include/FLAC/stream_encoder.h"
#include "../external/lame-3.100/include/lame.h"
// Encoder state and all I/O belong to the recorder writer, never audio callbacks.
class RecordingCodec final {
 HMODULE lib_=nullptr;std::ofstream* file_=nullptr;int format_=0,channels_=2,bits_=16;bool initialized_=false;
 FLAC__StreamEncoder* flac_=nullptr;lame_t mp3_=nullptr;
#define FN(name) decltype(&name) name##_p=nullptr
 FN(FLAC__stream_encoder_new);FN(FLAC__stream_encoder_delete);FN(FLAC__stream_encoder_set_channels);FN(FLAC__stream_encoder_set_bits_per_sample);FN(FLAC__stream_encoder_set_sample_rate);FN(FLAC__stream_encoder_set_compression_level);FN(FLAC__stream_encoder_init_stream);FN(FLAC__stream_encoder_process_interleaved);FN(FLAC__stream_encoder_finish);
 FN(lame_init);FN(lame_close);FN(lame_set_num_channels);FN(lame_set_in_samplerate);FN(lame_set_out_samplerate);FN(lame_set_brate);FN(lame_set_quality);FN(lame_init_params);FN(lame_encode_buffer_ieee_float);FN(lame_encode_flush);FN(lame_get_lametag_frame);FN(lame_get_id3v2_tag);
#undef FN
 template<class T>bool resolve(T& fn,const char* name){fn=reinterpret_cast<T>(GetProcAddress(lib_,name));return fn!=nullptr;}
 static FLAC__StreamEncoderWriteStatus writeFlac(const FLAC__StreamEncoder*,const FLAC__byte b[],size_t n,unsigned,unsigned,void* self){auto* s=static_cast<RecordingCodec*>(self);s->file_->write(reinterpret_cast<const char*>(b),std::streamsize(n));return *s->file_?FLAC__STREAM_ENCODER_WRITE_STATUS_OK:FLAC__STREAM_ENCODER_WRITE_STATUS_FATAL_ERROR;}
 static FLAC__StreamEncoderSeekStatus seekFlac(const FLAC__StreamEncoder*,FLAC__uint64 off,void* self){auto* s=static_cast<RecordingCodec*>(self);s->file_->seekp(std::streamoff(off));return *s->file_?FLAC__STREAM_ENCODER_SEEK_STATUS_OK:FLAC__STREAM_ENCODER_SEEK_STATUS_ERROR;}
 static FLAC__StreamEncoderTellStatus tellFlac(const FLAC__StreamEncoder*,FLAC__uint64* off,void* self){auto* s=static_cast<RecordingCodec*>(self);auto p=s->file_->tellp();if(p<0)return FLAC__STREAM_ENCODER_TELL_STATUS_ERROR;*off=FLAC__uint64(p);return FLAC__STREAM_ENCODER_TELL_STATUS_OK;}
public:
 ~RecordingCodec(){finish();if(lib_)FreeLibrary(lib_);}
 bool open(std::ofstream& file,int format,int rate,int bits,int channels,int bitrate,const std::filesystem::path& directory){
  file_=&file;format_=format;channels_=channels;bits_=bits;lib_=LoadLibraryExW((directory/(format==1?L"FLAC.dll":L"NRMP3.dll")).c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);if(!lib_)return false;
#define LOAD(name) if(!resolve(name##_p,#name))return false
  if(format==1){LOAD(FLAC__stream_encoder_new);LOAD(FLAC__stream_encoder_delete);LOAD(FLAC__stream_encoder_set_channels);LOAD(FLAC__stream_encoder_set_bits_per_sample);LOAD(FLAC__stream_encoder_set_sample_rate);LOAD(FLAC__stream_encoder_set_compression_level);LOAD(FLAC__stream_encoder_init_stream);LOAD(FLAC__stream_encoder_process_interleaved);LOAD(FLAC__stream_encoder_finish);
   flac_=FLAC__stream_encoder_new_p();if(!flac_)return false;
   return initialized_=FLAC__stream_encoder_set_channels_p(flac_,channels)&&FLAC__stream_encoder_set_bits_per_sample_p(flac_,bits)&&FLAC__stream_encoder_set_sample_rate_p(flac_,rate)&&FLAC__stream_encoder_set_compression_level_p(flac_,5)&&FLAC__stream_encoder_init_stream_p(flac_,writeFlac,seekFlac,tellFlac,nullptr,this)==FLAC__STREAM_ENCODER_INIT_STATUS_OK;
  }
  LOAD(lame_init);LOAD(lame_close);LOAD(lame_set_num_channels);LOAD(lame_set_in_samplerate);LOAD(lame_set_out_samplerate);LOAD(lame_set_brate);LOAD(lame_set_quality);LOAD(lame_init_params);LOAD(lame_encode_buffer_ieee_float);LOAD(lame_encode_flush);LOAD(lame_get_lametag_frame);LOAD(lame_get_id3v2_tag);
  mp3_=lame_init_p();if(!mp3_)return false;
  return initialized_=lame_set_num_channels_p(mp3_,channels)>=0&&lame_set_in_samplerate_p(mp3_,rate)>=0&&lame_set_out_samplerate_p(mp3_,48000)>=0&&lame_set_brate_p(mp3_,bitrate)>=0&&lame_set_quality_p(mp3_,2)>=0&&lame_init_params_p(mp3_)>=0;
#undef LOAD
 }
 bool write(const float* stereo,unsigned n){
  if(flac_){std::array<FLAC__int32,2048> pcm{};double scale=bits_==24?8388608.:32768.;for(unsigned i=0;i<n;i++)for(int c=0;c<channels_;c++){double v=channels_==1?.5*(double(stereo[2*i])+stereo[2*i+1]):stereo[2*i+c];if(!std::isfinite(v))v=0;pcm[i*channels_+c]=int(std::round(std::clamp(v,-1.,1.-1./scale)*scale));}return FLAC__stream_encoder_process_interleaved_p(flac_,pcm.data(),n)!=0;}
  if(mp3_){std::array<float,1024> l{},r{};for(unsigned i=0;i<n;i++){float a=std::isfinite(stereo[2*i])?stereo[2*i]:0,b=std::isfinite(stereo[2*i+1])?stereo[2*i+1]:0;l[i]=channels_==1?.5f*(a+b):a;r[i]=b;}std::array<unsigned char,16384> bytes{};int len=lame_encode_buffer_ieee_float_p(mp3_,l.data(),r.data(),int(n),bytes.data(),int(bytes.size()));if(len<0)return false;file_->write(reinterpret_cast<const char*>(bytes.data()),len);return bool(*file_);}
  return false;
 }
 bool finish(){bool ok=true;if(flac_){ok=FLAC__stream_encoder_finish_p(flac_)!=0;FLAC__stream_encoder_delete_p(flac_);flac_=nullptr;}if(mp3_&&initialized_){std::array<unsigned char,16384> bytes{};int n=lame_encode_flush_p(mp3_,bytes.data(),int(bytes.size()));if(n<0)ok=false;else file_->write(reinterpret_cast<const char*>(bytes.data()),n);size_t offset=lame_get_id3v2_tag_p(mp3_,nullptr,0),tag=lame_get_lametag_frame_p(mp3_,bytes.data(),bytes.size());if(tag&&tag<=bytes.size()){file_->seekp(std::streamoff(offset));file_->write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(tag));}lame_close_p(mp3_);mp3_=nullptr;}if(mp3_){lame_close_p(mp3_);mp3_=nullptr;}return ok&&(!file_||bool(*file_));}
};
