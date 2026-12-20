#include "wdspprobe.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QSettings>
#include <QStringList>

WDSPProbeResult WDSPProbe::inspect(const QString& path){
    WDSPProbeResult r;r.libraryPath=path;
    if(path.isEmpty()){r.details=QStringLiteral("Sem caminho de biblioteca WDSP.");return r;}
    QLibrary lib(path);
    if(!lib.load()){r.details=QStringLiteral("WDSP não carregada: ")+lib.errorString();return r;}
    r.loaded=true;
    const char* names[]={"OpenChannel","CloseChannel","SetChannelState","fexchange0",
      "SetRXAMode","SetRXAAGCMode","SetRXAPanelGain1","SetRXABandpassRun",
      "SetRXAANRRun","SetRXAEMNRRun","SetRXAEMNRgainMethod","SetRXAEMNRnpeMethod",
      "SetRXAEMNRaeRun","SetRXANNRRun","SetRXANNRModel","GetRXANNRModel","nr_af_version","nr_af_create","nr_af_process","nr_af_parameter","nr_af_latency"};
    QStringList missing;
    for(const char* name:names)if(!lib.resolve(name))missing<<QString::fromLatin1(name);
    r.apiValid=missing.empty();
    r.details=r.apiValid
        ? QStringLiteral("WDSP 2.11 + AF V08: ANR, EMNR e NNR diretos sobre áudio; sem cadeia de desmodulação.")
        : QStringLiteral("Biblioteca carregada, mas faltam símbolos: ")+missing.join(", ");
    lib.unload();return r;
}
WDSPProbeResult WDSPProbe::detect(){
    QSettings settings;
    const QString custom=settings.value("wdsp/library").toString();

    const QString app=QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    const QStringList filenames={"wdsp.dll","libwdsp.dll"};
#elif defined(Q_OS_MACOS)
    const QStringList filenames={"libwdsp.dylib"};
#else
    const QStringList filenames={"libwdsp.so","wdsp.so"};
#endif
    for(const auto& name:filenames){
        const QString file=QDir(app).filePath(name);
        if(QFileInfo::exists(file))return inspect(file);
    }
    if(QFileInfo::exists(custom))return inspect(custom);
    return {false,false,QString(),QStringLiteral("WDSP ainda não encontrada; configura a DLL/.so/.dylib no painel Diagnóstico.")};
}
