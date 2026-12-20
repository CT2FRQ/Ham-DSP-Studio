#pragma once
// Small reference-counted library loader shared by the DSP bridges.
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
class DynamicLibrary {
 void* handle_=nullptr;
public:
 DynamicLibrary()=default;DynamicLibrary(const DynamicLibrary&)=delete;DynamicLibrary& operator=(const DynamicLibrary&)=delete;
 ~DynamicLibrary(){unload();}
 bool load(const std::string& path){
  unload();if(path.empty())return false;
#ifdef _WIN32
  const int n=MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,nullptr,0);if(n<=0)return false;
  std::wstring wide(size_t(n),L'\0');MultiByteToWideChar(CP_UTF8,0,path.c_str(),-1,wide.data(),n);
 // Absolute path with backslashes: Windows then also finds fftw3.dll beside the library.
 for(wchar_t& ch:wide)if(ch==L'/')ch=L'\\';
  handle_=reinterpret_cast<void*>(LoadLibraryExW(wide.c_str(),nullptr,LOAD_WITH_ALTERED_SEARCH_PATH));
#else
  handle_=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);
#endif
  return handle_!=nullptr;
 }
 void* resolve(const char* name)const{
  if(!handle_)return nullptr;
#ifdef _WIN32
  return reinterpret_cast<void*>(GetProcAddress(reinterpret_cast<HMODULE>(handle_),name));
#else
  return dlsym(handle_,name);
#endif
 }
 void unload()noexcept{
  if(!handle_)return;
#ifdef _WIN32
  FreeLibrary(reinterpret_cast<HMODULE>(handle_));
#else
  dlclose(handle_);
#endif
  handle_=nullptr;
 }
};
