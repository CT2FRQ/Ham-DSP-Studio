#include "wdspbridge.h"
#include <array>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=2)return 2;WdspBridge b;
 if(b.open(argv[1],48000)){std::cerr<<"Legacy RXA DLL incorrectly accepted\n";return 1;}
 std::cout<<"Legacy RXA ABI rejected; use versioned AF V08 DLL.\n";return 0;
}
