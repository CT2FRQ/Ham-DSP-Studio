#pragma once
#include <QString>
struct WDSPProbeResult { bool loaded=false; bool apiValid=false; QString libraryPath; QString details; };
class WDSPProbe {
public:
    static WDSPProbeResult inspect(const QString& path);
    static WDSPProbeResult detect();
};
