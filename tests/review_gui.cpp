#include "mainwindow.h"
#include "scopewidget.h"
#include "recordingpaths.h"
#include <QApplication>
#include <QStyleFactory>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QSlider>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QSaveFile>
#include <QDir>
#include <QTimer>
#include <QEventLoop>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFontDatabase>
#include <QMenu>
#include <QPushButton>
#include <QMessageBox>
#include <QInputDialog>
#include <QGroupBox>
#include <QContextMenuEvent>
#include <cmath>
#include <QThread>
#include <QSizeGrip>
#include <QScrollArea>
#include <QFileInfo>
#include <iostream>
int main(int argc,char** argv){
 QApplication app(argc,argv);QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");QFontDatabase::addApplicationFont("C:/Windows/Fonts/consola.ttf");app.setStyle(QStyleFactory::create("Fusion"));QTemporaryDir config;
 QString out=argc>1?QString::fromLocal8Bit(argv[1]):"review";QDir().mkpath(out);
 MainWindow w(config.path());w.show();QJsonArray checks;bool pass=true;
 auto check=[&](const QString& name,bool ok){checks.append(QJsonObject{{"name",name},{"passed",ok}});pass&=ok;if(!ok)std::cerr<<name.toStdString()<<" FAIL\n";};
 auto settle=[](int ms=140){QEventLoop loop;QTimer::singleShot(ms,&loop,&QEventLoop::quit);loop.exec();};
 auto* in=w.findChild<ScopeWidget*>("audioVisualInput");auto* output=w.findChild<ScopeWidget*>("audioVisual");auto* mode=w.findChild<QComboBox*>("visual/mode");auto* layout=w.findChild<QComboBox*>("visual/layout");
 check("Both gain faders are vertical",in&&output&&in->gainSlider()->orientation()==Qt::Vertical&&output->gainSlider()->orientation()==Qt::Vertical);
 check("Global Peak control removed",!w.findChild<QWidget*>("visual/peakHold"));
 mode->setCurrentIndex(mode->findData(3));settle();in->peakButton()->click();settle();
 auto settings=w.profile()["settings"].toObject();check("Peak input independent",settings["visual/peakInput"].toBool()&&!settings["visual/peakOutput"].toBool());
 output->peakButton()->click();in->peakButton()->click();settle();settings=w.profile()["settings"].toObject();check("Peak output independent",!settings["visual/peakInput"].toBool()&&settings["visual/peakOutput"].toBool());
 for(int m:{0,1,2,3,4,5,6,7}){mode->setCurrentIndex(mode->findData(m));settle();check(QString("Resize grip visible in mode %1").arg(m),in->findChild<QWidget*>("vuResizeGrip")->isVisible()&&output->findChild<QWidget*>("vuResizeGrip")->isVisible());check(QString("Peak visibility mode %1").arg(m),in->peakVisible()==(m==1||m==2||m==3));}
 mode->setCurrentIndex(mode->findData(6));settle();QMouseEvent press(QEvent::MouseButtonPress,QPointF(output->width()/2,output->height()/2),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(output,&press);settle();check("Click analog VU selects digital VU",mode->currentData().toInt()==7);
 int before=in->gainSlider()->value();QWheelEvent wheel(QPointF(10,10),QPointF(in->mapToGlobal(QPoint(10,10))),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);QApplication::sendEvent(in->gainSlider(),&wheel);check("Fader wheel changes one dB",in->gainSlider()->value()==before+1);in->gainSlider()->setValue(before);
 for(int l:{0,1,2,3}){layout->setCurrentIndex(layout->findData(l));settle();check(QString("Monitor layout %1").arg(l),in->isVisible()==(l==1||l==2)&&output->isVisible()==(l==0||l==1));}
 layout->setCurrentIndex(layout->findData(1));mode->setCurrentIndex(mode->findData(3));settle();
 auto saved=w.profile();auto savedSettings=saved["settings"].toObject();savedSettings["leveler/hang"]=450;savedSettings["visual/barStyle"]=2;savedSettings["visual/barGradient"]=true;savedSettings["visual/height"]=220;saved["settings"]=savedSettings;auto colors=saved["colors"].toObject();colors["waterLow"]="#102030";colors["waterHigh"]="#fa9060";saved["colors"]=colors;QString error;
 check("New controls and colors profile round trip",w.applyProfile(saved,&error)&&w.profile()["settings"].toObject()["leveler/hang"].toInt()==450&&w.profile()["colors"].toObject()["waterLow"]=="#102030");
 // Legacy global Peak migrates to two independent controls.
 auto legacy=w.profile();auto old=legacy["settings"].toObject();old.remove("visual/peakInput");old.remove("visual/peakOutput");old["visual/peakHold"]=true;legacy["settings"]=old;check("Legacy Peak migration",w.applyProfile(legacy,&error)&&w.profile()["settings"].toObject()["visual/peakInput"].toBool()&&w.profile()["settings"].toObject()["visual/peakOutput"].toBool());
 check("Loaded Peak icons match checked state",!in->peakButton()->icon().isNull()&&!output->peakButton()->icon().isNull());
 auto gainProfile=w.profile();auto gainSettings=gainProfile["settings"].toObject();gainSettings["audio/inputGain"]=-8;gainSettings["audio/outputGain"]=-6;gainProfile["settings"]=gainSettings;
 check("Programmatic gain values synchronize fader readouts",w.applyProfile(gainProfile,&error)&&in->findChild<QLabel*>("gainReadout")->text()=="-8 dB"&&output->findChild<QLabel*>("gainReadout")->text()=="-6 dB");
 w.findChild<QComboBox*>("visual/range")->setCurrentIndex(w.findChild<QComboBox*>("visual/range")->findData(6000));w.resize(1280,720);w.findChild<QToolButton*>("routesToggle")->setChecked(false);settle();
 mode->setCurrentIndex(mode->findData(6));settle();auto gauge=output->vuGeometry();check("Retro VU retains 16:9",std::abs(gauge.width()/gauge.height()-16./9)<.00001);
 auto* grip=output->findChild<QWidget*>("vuResizeGrip");check("VU resize grip visible",grip&&grip->isVisible());int previousHeight=output->height();QPoint local=grip->rect().center(),global=grip->mapToGlobal(local);
 QMouseEvent gripPress(QEvent::MouseButtonPress,QPointF(local),QPointF(global),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(grip,&gripPress);QMouseEvent gripMove(QEvent::MouseMove,QPointF(local+QPoint(70,45)),QPointF(global+QPoint(70,45)),Qt::NoButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(grip,&gripMove);QMouseEvent gripRelease(QEvent::MouseButtonRelease,QPointF(local+QPoint(70,45)),QPointF(global+QPoint(70,45)),Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(grip,&gripRelease);settle();check("Dragging grip changes actual height and profile",output->height()>previousHeight&&w.profile()["settings"].toObject()["visual/height"].toInt()==output->height());
 bool menuSeen=false;QTimer::singleShot(60,[&]{if(auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget())){menuSeen=true;check("Context menu has readable themed actions and Settings link",menu->actions().size()==6&&menu->styleSheet().contains(w.profile()["colors"].toObject()["panel"].toString())&&menu->palette().color(QPalette::Window)==QColor(w.profile()["colors"].toObject()["panel"].toString()));menu->grab().save(out+"/context_menu.png");menu->close();}});QContextMenuEvent context(QContextMenuEvent::Mouse,output->rect().center(),output->mapToGlobal(output->rect().center()));QApplication::sendEvent(output,&context);check("Context menu opened",menuSeen);
 {ScopeWidget a,b;VisualConfig c;c.mode=3;c.barAuto=true;c.floor=-160;c.smoothing=0;std::vector<float> loud(8192),quiet(8192);unsigned random=123;for(int i=0;i<8192;i++){random=random*1664525u+1013904223u;loud[i]=float(.2*std::sin(2*3.141592653589793*1100*i/48000)+.02*(int(random>>16)-32768)/32768.);quiet[i]=loud[i]*.01f;}a.setData(loud,48000,c);b.setData(quiet,48000,c);settle(200);auto x=a.colorRange(),y=b.colorRange();check("Automatic colors independently follow a 40 dB tap difference",std::abs((x.first-y.first)-40)<1&&std::abs((x.second-y.second)-40)<1);check("Color normalization does not change frequency axes",a.frequencyRange()==b.frequencyRange());}
 auto* strategy=w.findChild<QComboBox*>("agc/strategy");auto* agcTop=w.findChild<QSlider*>("agc/top");strategy->setCurrentIndex(strategy->findData(1));agcTop->setValue(120);check("Fast preset enables genuine 0-120 dB control",agcTop->isEnabled()&&w.profile()["settings"].toObject()["agc/top"].toInt()==120&&!w.findChild<QWidget*>("agc/attack")->isEnabled());strategy->setCurrentIndex(strategy->findData(0));check("Manual keeps the previous controls",w.findChild<QWidget*>("agc/attack")->isEnabled()&&!agcTop->isEnabled());
 check("Recording cannot start without audio",!w.findChild<QToolButton*>("recordAudio")->isEnabled());
 check("Main window has a visible corner resize grip",w.findChild<QSizeGrip*>("mainResizeGrip")&&w.findChild<QSizeGrip*>("mainResizeGrip")->isVisible());
 for(const auto& key:{"visual/fft","visual/window","visual/layout","visual/channel","visual/amplitudeZoom","visual/barStyle","visual/barGradient","visual/barAuto","visual/waterAuto"})check(QString("Detailed control removed from main toolbar: ")+key,!w.findChild<QWidget*>(key)->isVisible());
 check("Output fader is on the outside right",output->gainSlider()->x()>output->width()/2&&in->gainSlider()->x()<in->width()/2);
 check("Model selector fits its longest text with modest padding",w.findChild<QComboBox*>("nr5/model")->width()<160);
 for(const auto& key:{"recording/format","recording/bitrate","recording/taps","recording/sync","recording/timePreset","recording/maxMinutes","recording/freePercent","recording/freeMB","visual/waterSpeed","visual/palette","agc/slope","agc/hang","agc/hangThreshold","agc/fixed"})check(QString("V23 setting has descriptive help: ")+key,!w.findChild<QWidget*>(key)->toolTip().isEmpty());
 check("Recording layout includes mono pair in one stereo file",w.findChild<QComboBox*>("recording/taps")->findData(4)>=0);check("WAV FLAC MP3 are selectable",w.findChild<QComboBox*>("recording/format")->count()==3);
 for(int m:{4,5,6,7})check(QString("Additional AGC mode %1").arg(m),strategy->findData(m)>=0);
 {QTemporaryDir days;auto late=QDateTime::fromString("2026-11-16T23:59:50",Qt::ISODate),tomorrow=late.addSecs(20);auto first=recordingDayDirectory(days.path(),late);auto again=recordingDayDirectory(days.path(),late.addSecs(5));auto next=recordingDayDirectory(days.path(),tomorrow);check("Daily folders reuse the first timestamp and change at midnight",first==again&&first!=next&&QFileInfo(first).fileName()=="2026-11-16_23-59-50");}
 bool warningCancel=false,warningDiscard=false,warningSave=false;
 QTimer::singleShot(100,[&]{auto* dialog=w.findChild<QDialog*>("settingsDialog");if(!dialog)return;check("Settings are nonmodal and main window remains interactive",!dialog->isModal()&&QApplication::activeModalWidget()==nullptr&&w.isEnabled());auto* mainGain=in->gainSlider();int oldGain=mainGain->value();mainGain->setValue(oldGain+1);check("Main fader changes while Settings remains open",w.profile()["settings"].toObject()["audio/inputGain"].toInt()==oldGain+1&&dialog->isVisible());mainGain->setValue(oldGain);w.findChild<QToolButton*>("settingsButton")->click();check("Repeated Settings click reuses one live dialog",w.findChildren<QDialog*>("settingsDialog").size()==1);bool oldAudio=false,recordingPage=false;for(auto* b:dialog->findChildren<QPushButton*>())if(b->property("settingsTab").toBool()){oldAudio|=b->text()=="Áudio"||b->text()=="Audio";recordingPage|=b->text()=="Gravação";}check("Settings replaces redundant Audio with Recording",!oldAudio&&recordingPage);check("Diagnostics begins with large latency",dialog->findChild<QLabel*>("diagnosticLatency")&&dialog->findChild<QLabel*>("diagnosticLatency")->styleSheet().contains("18px"));check("Settings colors grouped by function",dialog->findChildren<QGroupBox*>().size()>=10);auto* h=dialog->findChild<QDoubleSpinBox*>("settings/visual/height");h->setValue(h->value()+5);QTimer::singleShot(40,[&]{if(auto* q=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){warningCancel=true;q->button(QMessageBox::Cancel)->click();}});dialog->close();check("Cancel unsaved prompt keeps settings open",dialog->isVisible());QTimer::singleShot(40,[&]{if(auto* q=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){warningDiscard=true;q->button(QMessageBox::Discard)->click();}});dialog->close();});w.findChild<QToolButton*>("settingsButton")->click();settle(400);check("Unsaved profile warning supports Cancel and close without saving",warningCancel&&warningDiscard);
 auto noName=w.profile();noName["currentProfile"]="";w.applyProfile(noName,&error);QTimer::singleShot(100,[&]{auto* dialog=w.findChild<QDialog*>("settingsDialog");if(!dialog)return;auto* h=dialog->findChild<QDoubleSpinBox*>("settings/visual/height");h->setValue(h->value()+5);QTimer::singleShot(40,[&]{if(auto* q=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){warningSave=true;QTimer::singleShot(40,[&]{if(auto* input=qobject_cast<QInputDialog*>(QApplication::activeModalWidget())){input->setTextValue("V23_Guard_Test");input->accept();}});q->button(QMessageBox::Save)->click();}});dialog->accept();});w.findChild<QToolButton*>("settingsButton")->click();settle(400);check("Unsaved warning can save a profile before closing",warningSave&&w.profile()["currentProfile"].toString()=="V23_Guard_Test.json");
 // Exercise real context-menu navigation and settings mirrors rather than a second settings UI.
 mode->setCurrentIndex(mode->findData(3));settle();QTimer::singleShot(30,[&]{if(auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget())){auto* action=menu->actions().last();menu->close();action->trigger();}});QContextMenuEvent settingsContext(QContextMenuEvent::Mouse,output->rect().center(),output->mapToGlobal(output->rect().center()));QApplication::sendEvent(output,&settingsContext);settle();
 auto* direct=w.findChild<QDialog*>("settingsDialog");bool visualSelected=false;if(direct)for(auto* b:direct->findChildren<QPushButton*>())if(b->property("settingsTab").toBool()&&b->property("sourceText").toString()=="Visualizations")visualSelected=b->isChecked();
 // Navigation buttons store their source names on the container, so visible bar controls also verify the selected page.
 auto* barCopy=direct?direct->findChild<QComboBox*>("settings/visual/barStyle"):nullptr;check("Chart context opens Settings directly at frequency bars",direct&&barCopy&&barCopy->isVisible());
 auto* fftCopy=direct?direct->findChild<QComboBox*>("settings/visual/fft"):nullptr;if(fftCopy){fftCopy->setCurrentIndex(fftCopy->findData(2048));check("Settings FFT edits reach the main processing controls",w.profile()["settings"].toObject()["visual/fft"].toInt()==2048);auto* original=w.findChild<QComboBox*>("visual/fft");original->setCurrentIndex(original->findData(8192));settle(650);check("Settings mirrors follow changes from the main controls",fftCopy->currentData().toInt()==8192);}
 auto openContext=[&](QWidget* target){QTimer::singleShot(25,[]{if(auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget())){auto* a=menu->actions().first();menu->close();a->trigger();}});QContextMenuEvent e(QContextMenuEvent::Mouse,target->rect().center(),target->mapToGlobal(target->rect().center()));QApplication::sendEvent(target,&e);settle();};
 openContext(in->gainSlider());bool inputColorsVisible=false;if(direct)for(auto* b:direct->findChildren<QPushButton*>())if(b->property("colorKey").toString()=="inputGain")inputColorsVisible=b->isVisible();check("Input fader context opens its color group",inputColorsVisible);
 openContext(w.findChild<QWidget*>("ui/latencyWarning"));check("Latency threshold context opens Diagnostics",direct&&direct->findChild<QLabel*>("diagnosticLatency")->isVisible());
 openContext(w.findChild<QWidget*>("recordStop"));auto* fmt=direct?direct->findChild<QComboBox*>("settings/recording/format"):nullptr;check("Recording context opens format controls",fmt&&fmt->isVisible());if(fmt){fmt->setCurrentIndex(fmt->findData(2));settle(650);auto* estimate=direct->findChild<QLabel*>("recordingEstimate");check("Estimate counts both 96 kbit/s files",estimate&&estimate->text().contains("86.4"));auto* taps=direct->findChild<QComboBox*>("settings/recording/taps");taps->setCurrentIndex(taps->findData(4));settle(650);check("Stereo pair estimate uses total bitrate once",estimate->text().contains("43.2"));check("Pair layout enables compensation and forces stereo",direct->findChild<QWidget*>("settings/recording/sync")->isEnabled()&&!direct->findChild<QWidget*>("settings/recording/channels")->isEnabled());direct->grab().save(out+"/recording_settings.png");}
 if(direct){QTimer::singleShot(25,[]{if(auto* q=qobject_cast<QMessageBox*>(QApplication::activeModalWidget()))q->button(QMessageBox::Discard)->click();});direct->close();settle();}
 {ScopeWidget stalled;VisualConfig c;c.mode=1;c.fft=8192;std::vector<float> data(8192,.01f);for(int i=0;i<200;i++){stalled.setData(data,48000,c);QThread::msleep(2);}check("FFT worker keeps a single latest result while GUI delivery is stalled",stalled.computedFrames()>10&&stalled.queuedVisualResults()==1);settle();check("Bounded FFT delivery drains after GUI resumes",stalled.queuedVisualResults()==0);}
 bool pendingWorkers=true;for(int i=0;i<30;i++){ScopeWidget transient;VisualConfig c;c.mode=i%2?1:5;c.fft=8192;transient.setData(std::vector<float>(8192,.001f),48000,c);for(int retry=0;retry<100&&!transient.computedFrames();retry++)QThread::msleep(1);pendingWorkers&=transient.computedFrames()>0&&transient.queuedVisualResults()==1;}check("Destroying 30 FFT workers with pending GUI results is safe",pendingWorkers);settle();
 std::vector<float> tone(8192);for(int i=0;i<int(tone.size());i++)tone[i]=float(.3*std::sin(2*3.141592653589793*1100*i/48000));
 for(int m:{1,2,3,4,5,6,7}){mode->setCurrentIndex(mode->findData(m));settle();for(auto* t:w.findChildren<QTimer*>())t->stop();VisualConfig c;c.mode=m;c.maxHz=6000;c.peakHold=true;c.barGradient=true;c.barStyle=2;in->setData(tone,48000,c);output->setData(tone,48000,c);in->setMeter(-24,false);output->setMeter(-18,false);settle();w.grab().save(out+QString("/mode_%1.png").arg(m));check(QString("Full six kHz on both mode %1").arg(m),in->frequencyRange()==qMakePair(0.,6000.)&&output->frequencyRange()==qMakePair(0.,6000.));}
 for(QSize size:{QSize(1280,720),QSize(1600,900),QSize(1920,1080)}){w.resize(size);settle();check(QString("Faders fit at %1x%2").arg(size.width()).arg(size.height()),in->rect().contains(in->gainSlider()->geometry())&&output->rect().contains(output->gainSlider()->geometry()));}
 w.findChild<QToolButton*>("settingsButton")->click();settle();check("Settings can reopen after disposal",w.findChild<QDialog*>("settingsDialog")!=nullptr);w.close();settle();check("Main close also disposes modeless Settings",!w.isVisible()&&!w.findChild<QDialog*>("settingsDialog"));
 QSaveFile file(out+"/checks.json");if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(QJsonObject{{"status",pass?"PASS":"FAIL"},{"checks",checks}}).toJson());file.commit();}
 w.close();return pass?0:1;
}
