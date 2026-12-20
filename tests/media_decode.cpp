#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <iostream>
using Microsoft::WRL::ComPtr;
static void word(std::ofstream& o,unsigned x){char v[]={char(x),char(x>>8)};o.write(v,2);}static void dword(std::ofstream& o,unsigned x){word(o,x);word(o,x>>16);}
int wmain(int argc,wchar_t** argv){if(argc<3)return 2;HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(hr))return 3;hr=MFStartup(MF_VERSION);if(FAILED(hr))return 4;
 ComPtr<IMFSourceReader> reader;hr=MFCreateSourceReaderFromURL(argv[1],nullptr,&reader);if(FAILED(hr)){std::cerr<<"reader "<<std::hex<<hr;return 5;}reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE);reader->SetStreamSelection(MF_SOURCE_READER_FIRST_AUDIO_STREAM,TRUE);ComPtr<IMFMediaType> type;MFCreateMediaType(&type);type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio);type->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM);type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16);hr=reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,nullptr,type.Get());if(FAILED(hr)){std::cerr<<"format "<<std::hex<<hr;return 6;}reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,&type);UINT32 rate=0,channels=0;type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,&rate);type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS,&channels);std::ofstream output(std::filesystem::path(argv[2]),std::ios::binary);char zero[44]={};output.write(zero,44);unsigned bytes=0;
 while(true){DWORD flags=0;ComPtr<IMFSample> sample;hr=reader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM,0,nullptr,&flags,nullptr,&sample);if(FAILED(hr))return 7;if(sample){ComPtr<IMFMediaBuffer> buffer;sample->ConvertToContiguousBuffer(&buffer);BYTE* data=nullptr;DWORD size=0;buffer->Lock(&data,nullptr,&size);output.write(reinterpret_cast<char*>(data),size);bytes+=size;buffer->Unlock();}if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;}
 output.seekp(0);output.write("RIFF",4);dword(output,bytes+36);output.write("WAVEfmt ",8);dword(output,16);word(output,1);word(output,channels);dword(output,rate);dword(output,rate*channels*2);word(output,channels*2);word(output,16);output.write("data",4);dword(output,bytes);output.close();reader.Reset();MFShutdown();CoUninitialize();return 0;
}
