#pragma once
#include <QDateTime>
#include <QDir>
inline QString recordingDayDirectory(const QString& basePath,const QDateTime& start){QDir base(basePath);base.mkpath(".");auto names=base.entryList({start.toString("yyyy-MM-dd")+"_*"},QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name);auto name=names.isEmpty()?start.toString("yyyy-MM-dd_HH-mm-ss"):names.first();base.mkpath(name);return base.filePath(name);}
