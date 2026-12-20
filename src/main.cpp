#include <QApplication>
#include <QIcon>
#include <QStyleFactory>
#include <QScreen>
#include <QTimer>
#include <QSaveFile>
#include <QJsonDocument>
#include "mainwindow.h"
int main(int argc,char** argv){
 QApplication app(argc,argv);app.setWindowIcon(QIcon(":/icons/app.png"));app.setApplicationName("Ham DSP Studio");app.setApplicationVersion("27.0");app.setOrganizationName("HamDSPStudio");app.setStyle(QStyleFactory::create("Fusion"));
 QStringList args=app.arguments();auto argument=[&](const QString& key){int i=args.indexOf(key);return i>=0?args.value(i+1):QString();};
 MainWindow window(argument("--config-dir"));window.show();
 if(!args.contains("--smoke-test")&&!args.contains("--ui-test")&&!args.contains("--export-defaults"))window.startServices();
 if(args.contains("--smoke-test"))QTimer::singleShot(1200,&app,[&]{QString file=argument("--smoke-test");if(!file.isEmpty())window.grab().save(file);window.close();app.quit();});
 if(args.contains("--ui-test"))QTimer::singleShot(500,&app,[&]{bool ok=window.runUiTests(argument("--ui-test"));window.close();app.exit(ok?0:1);});
 if(args.contains("--export-defaults"))QTimer::singleShot(100,&app,[&]{QSaveFile file(argument("--export-defaults"));if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(window.profile()).toJson());file.commit();}window.close();app.quit();});
 return app.exec();
}
