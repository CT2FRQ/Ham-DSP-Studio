// Date and time of the build, shown in the title and in Avançado / Diagnóstico.
#include "buildstamp.h"
const char* nrBuildStamp(){return NR_BUILD_STAMP;}
// Program version shown to the user and used by COMPILAR.cmd / FAZER_ZIP.cmd for the ZIP name.
// Change it here for every delivery: V2.7.12, V2.7.13… (up to V27.11 it was written V27.x).
const char* nrVersion(){return "V2.7.13";}
