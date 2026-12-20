#pragma once
// V2.7.15: new-version notice. Reads the list of Releases of CT2FRQ/Ham-DSP-Studio on GitHub
// (tags V2.7.x, pre-releases included while the program is being tested) and finds the newest.
#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QString>
#include <QVector>
#include <algorithm>
struct ReleaseInfo {QString tag,url;};
// "V2.7.15" -> {2,7,14}. Only tags of the form V<a>.<b>.<c> count (older V27.x builds were never published).
inline QVector<int> releaseVersion(const QString& tag){
 static const QRegularExpression form("^[Vv]?(\\d+)\\.(\\d+)\\.(\\d+)$");
 const auto m=form.match(tag.trimmed());if(!m.hasMatch())return {};
 return {m.captured(1).toInt(),m.captured(2).toInt(),m.captured(3).toInt()};
}
inline bool releaseNewer(const QString& candidate,const QString& current){
 const auto a=releaseVersion(candidate),b=releaseVersion(current);if(a.isEmpty()||b.isEmpty())return false;
 return std::lexicographical_compare(b.begin(),b.end(),a.begin(),a.end());
}
inline ReleaseInfo newestRelease(const QByteArray& json){
 ReleaseInfo best;const auto doc=QJsonDocument::fromJson(json);if(!doc.isArray())return best;
 for(const auto& item:doc.array()){const auto r=item.toObject();if(r.value("draft").toBool())continue;
  const QString tag=r.value("tag_name").toString();if(releaseVersion(tag).isEmpty())continue;
  if(best.tag.isEmpty()||releaseNewer(tag,best.tag))best={tag,r.value("html_url").toString()};}
 return best;
}
