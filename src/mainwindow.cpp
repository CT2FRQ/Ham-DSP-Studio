#include <QTime>
#include <QStandardPaths>
#include <QPaintEvent>
#include <QStorageInfo>
#include "mainwindow.h"
#include "scopewidget.h"
#include "flowlayout.h"
#include "chainwidgets.h"
#include "parameterhelp.h"
#include "recordingpaths.h"
#include "materialsurface.h"
#include <QImageReader>
#include <QStyleOptionComboBox>
#include <QSplitter>
#include <QResizeEvent>
#include <QMouseEvent>
#include <QToolTip>
#include <QApplication>
#include <QAbstractButton>
#include <QCoreApplication>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QComboBox>
#include <QToolButton>
#include <QPushButton>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QSlider>
#include <QProgressBar>
#include <QTabBar>
#include <QTabWidget>
#include <QStackedWidget>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QFileDialog>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QInputDialog>
#include <QGraphicsDropShadowEffect>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSaveFile>
#include <QDir>
#include <QFileInfo>
#include <QScreen>
#include <QTimer>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <QCloseEvent>
#include <QCryptographicHash>
#include <QSettings>
#include <QGroupBox>
#include <QDesktopServices>
#include <QDateTime>
#include <QUrl>
#include <QPainter>
#include <functional>
#include <QEventLoop>
#include <QCursor>
#include <QShowEvent>
#include <QSizeGrip>
#include <QMenu>
#include <QContextMenuEvent>
#include <cmath>
#include <algorithm>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include "updatecheck.h"
namespace {
class GuardedSettings final:public QDialog {public:using QDialog::QDialog;std::function<bool()> permitClose;void done(int result)override{if(!permitClose||permitClose())QDialog::done(result);}};
QString tx(const QString& source){return QCoreApplication::translate("MainWindow",source.toUtf8().constData());}
template<class T>T* caption(T* w,const QString& source){w->setProperty("sourceText",source);w->setText(tx(source));return w;}
QLabel* textLabel(const QString& s){auto* w=caption(new QLabel,s);w->setWordWrap(true);return w;}
QPushButton* button(const QString& s){return caption(new QPushButton,s);}
class Numeric:public QDoubleSpinBox {
 int delta_=0;
protected:void wheelEvent(QWheelEvent* e)override{delta_+=e->angleDelta().y();int steps=delta_/120;delta_-=steps*120;if(steps)stepBy(steps);e->accept();}
public:explicit Numeric(QWidget* p=nullptr):QDoubleSpinBox(p){setKeyboardTracking(false);setFocusPolicy(Qt::StrongFocus);setMinimumWidth(88);setMaximumWidth(108);setButtonSymbols(QAbstractSpinBox::UpDownArrows);setAlignment(Qt::AlignCenter);}
};
class CompactStack:public QStackedWidget {
public:using QStackedWidget::QStackedWidget;
 QSize sizeHint()const override{return currentWidget()?currentWidget()->sizeHint():QSize(200,90);}
 QSize minimumSizeHint()const override{return QSize(200,80);}
 int heightForWidth(int w)const override{return currentWidget()?currentWidget()->heightForWidth(w):80;}
 bool hasHeightForWidth()const override{return true;}
protected:void resizeEvent(QResizeEvent* e)override{QStackedWidget::resizeEvent(e);if(!currentWidget())return;int h=currentWidget()->layout()->totalHeightForWidth(width());if(h<0)h=currentWidget()->sizeHint().height();int wanted=std::max(60,h+4);if(height()!=wanted)setFixedHeight(wanted);}
};
// Header wraps transport onto a second row at narrow logical widths.
class StudioHeader final:public QWidget {
 QGridLayout* grid_;QWidget *left_,*brand_,*right_;bool narrow_=false;
 void arrange(bool narrow){grid_->removeWidget(left_);grid_->removeWidget(brand_);grid_->removeWidget(right_);grid_->addWidget(left_,0,0,Qt::AlignLeft|Qt::AlignVCenter);grid_->addWidget(brand_,0,1,Qt::AlignCenter);grid_->addWidget(right_,narrow?1:0,narrow?0:2,1,narrow?2:1,Qt::AlignRight|Qt::AlignVCenter);int side=narrow?0:right_->sizeHint().width();grid_->setColumnMinimumWidth(0,side);grid_->setColumnMinimumWidth(2,side);grid_->setColumnStretch(0,narrow?0:1);grid_->setColumnStretch(1,narrow?1:0);grid_->setColumnStretch(2,narrow?0:1);narrow_=narrow;setMinimumHeight(grid_->sizeHint().height());updateGeometry();}
public:
 StudioHeader(QWidget* left,QWidget* brand,QWidget* right):left_(left),brand_(brand),right_(right){setObjectName("studioHeader");grid_=new QGridLayout(this);grid_->setSizeConstraint(QLayout::SetNoConstraint);grid_->setContentsMargins(0,0,0,0);grid_->setSpacing(6);arrange(true);}
QSize minimumSizeHint()const override{return QSize(480,32);}
protected:void resizeEvent(QResizeEvent* e)override{if((width()<1000)!=narrow_)arrange(width()<1000);QWidget::resizeEvent(e);}
};
class SettingsPages final:public QWidget {
 QStackedWidget* pages_;FlowLayout* flow_;QList<QPushButton*> buttons_;
public:
 explicit SettingsPages(QWidget* parent=nullptr):QWidget(parent){auto* v=new QVBoxLayout(this);v->setContentsMargins(0,0,0,0);v->setSpacing(6);auto* nav=new QWidget;nav->setObjectName("settingsNavigation");flow_=new FlowLayout(nav,4);v->addWidget(nav);pages_=new QStackedWidget;v->addWidget(pages_,1);}
 void addTab(QWidget* page,const QString& title){int i=pages_->addWidget(page);auto* b=new QPushButton(title);b->setProperty("settingsTab",true);b->setCheckable(true);b->setChecked(i==0);b->setToolTip(title);buttons_<<b;flow_->addWidget(b);connect(b,&QPushButton::clicked,this,[this,i]{pages_->setCurrentIndex(i);for(int k=0;k<buttons_.size();k++)buttons_[k]->setChecked(k==i);});}
 void setNames(const QStringList& names){for(int i=0;i<buttons_.size()&&i<names.size();i++){buttons_[i]->setText(tx(names[i]));buttons_[i]->setToolTip(tx(names[i]));}}
 void selectPage(int i){if(i<0||i>=buttons_.size())return;buttons_[i]->click();}
 bool navigationFits()const{for(auto* b:buttons_)if(!b->parentWidget()->rect().contains(b->geometry()))return false;return true;}
};
QWidget* card(QWidget* content){auto* frame=new QFrame;frame->setObjectName("card");auto* layout=new QVBoxLayout(frame);layout->setContentsMargins(10,7,10,7);layout->addWidget(content);return frame;}
QStringList languages(){return {"pt_PT","en_GB","fr_FR","es_ES","de_DE","it_IT","nl_NL","pl_PL"};}
}
// V27: DSP load history for the diagnostics page. One point per second; the line takes the
// colour of the filter in use, so the change when switching NR5 and NR5+ is easy to read.
const char* nrBuildStamp();const char* nrVersion();
// V27.4: AUTO level meter. Top bar: band noise. Bottom bar: voice level (strong part of the
// last seconds) with the switch point and its return point. Click or drag on the bars to move
// the switch point; it is stored as dB above the noise, so it follows the band noise.
class AutoLevelMeter final:public QWidget{
public:
 std::function<void(double)> moved;
 AutoLevelMeter(){setMinimumHeight(58);setMouseTracking(false);setCursor(Qt::PointingHandCursor);setToolTip(tx("Clica ou arrasta para mudar o ponto de troca para o filtro de sinal forte."));}
 void colors(const QColor& weak,const QColor& strong){weakColor_=weak;strongColor_=strong;}
 void set(double noise,double signal,double on,double off,bool strong,bool active){noise_=noise;sig_=sig_<-119?signal:sig_+0.35*(signal-sig_);on_=on;off_=off;strong_=strong;active_=active;update();}
protected:
 double x(double db)const{return area().left()+area().width()*(std::clamp(db,lo_,hi_)-lo_)/(hi_-lo_);}
 double db(double px)const{return lo_+(px-area().left())/area().width()*(hi_-lo_);}
 QRectF area()const{return QRectF(rect()).adjusted(66,4,-8,-14);}
 void mousePressEvent(QMouseEvent* e)override{if(moved&&active_)moved(db(e->position().x())-noise_);}
 void mouseMoveEvent(QMouseEvent* e)override{if(moved&&active_&&(e->buttons()&Qt::LeftButton))moved(db(e->position().x())-noise_);}
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const QRectF a=area();p.setFont(QFont(font().family(),8));
  const double h=(a.height()-4)/2;const QRectF top(a.left(),a.top(),a.width(),h),bottom(a.left(),a.top()+h+4,a.width(),h);
  p.fillRect(top,QColor(28,30,36));p.fillRect(bottom,QColor(28,30,36));
  p.setPen(QColor(170,175,185));p.drawText(QRectF(0,top.top(),62,h),Qt::AlignRight|Qt::AlignVCenter,tx("Ruído"));p.drawText(QRectF(0,bottom.top(),62,h),Qt::AlignRight|Qt::AlignVCenter,"Sinal");
  if(!active_){p.fillRect(a,QColor(28,30,36));p.drawText(a,Qt::AlignCenter,tx("Medição com AUTO ligado e o áudio a correr"));return;}
  p.fillRect(QRectF(top.left(),top.top(),x(noise_)-top.left(),h),QColor(110,120,140));
  p.fillRect(QRectF(bottom.left(),bottom.top(),x(sig_)-bottom.left(),h),strong_?strongColor_:weakColor_);
  p.fillRect(QRectF(x(off_),a.top(),std::max(1.0,x(on_)-x(off_)),a.height()),QColor(255,170,40,45));
  p.setPen(QPen(QColor(255,170,40),2));p.drawLine(QPointF(x(on_),a.top()-2),QPointF(x(on_),a.bottom()+2));
  p.setPen(QPen(QColor(255,170,40,140),1,Qt::DashLine));p.drawLine(QPointF(x(off_),a.top()),QPointF(x(off_),a.bottom()));
  p.setPen(QColor(150,155,165));for(int d=-90;d<=0;d+=10){const double px=x(d);p.drawLine(QPointF(px,a.bottom()),QPointF(px,a.bottom()+3));if(d%20==0)p.drawText(QRectF(px-20,a.bottom()+2,40,12),Qt::AlignCenter,QString::number(d));}
  p.setPen(QColor(230,230,235));p.drawText(top.adjusted(4,0,-4,0),Qt::AlignRight|Qt::AlignVCenter,QString("%1 dBFS").arg(noise_,0,'f',0));
  p.drawText(bottom.adjusted(4,0,-4,0),Qt::AlignRight|Qt::AlignVCenter,tx("%1 dB acima do ruído · troca aos %2 dB").arg(std::max(0.0,sig_-noise_),0,'f',0).arg(on_-noise_,0,'f',0));
 }
private:
 double lo_=-90,hi_=0,noise_=-120,sig_=-120,on_=-60,off_=-64;bool strong_=false,active_=false;QColor weakColor_{255,121,0},strongColor_{53,200,117};
};
class DspLoadGraph final:public QWidget{
public:
 DspLoadGraph(const QVector<double>* v,const QVector<QString>* f):values_(v),filters_(f){setMinimumHeight(150);}
protected:
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const QRectF area=rect().adjusted(38,8,-8,-20);p.fillRect(rect(),QColor(20,22,26));
  double top=10;for(double v:*values_)top=std::max(top,v*1.2);top=std::ceil(top/20)*20;
  p.setPen(QColor(70,74,82));p.setFont(QFont(font().family(),8));
  for(int k=0;k<=4;k++){const double y=area.bottom()-area.height()*k/4;p.drawLine(QPointF(area.left(),y),QPointF(area.right(),y));p.drawText(QRectF(0,y-8,34,16),Qt::AlignRight|Qt::AlignVCenter,QString("%1%").arg(top*k/4,0,'f',0));}
  p.drawText(QRectF(area.left(),area.bottom()+3,area.width(),14),Qt::AlignLeft,"−5 min");p.drawText(QRectF(area.left(),area.bottom()+3,area.width(),14),Qt::AlignRight,"agora");
  const int n=values_->size();if(n<2)return;
  auto colour=[](const QString& f){static const QMap<QString,QColor> c{{"NR2",QColor(40,200,110)},{"NR2+",QColor(120,230,90)},{"NR5",QColor(255,170,40)},{"NR5+",QColor(255,110,170)},{"AUTO",QColor(80,200,230)},{"OFF",QColor(160,160,160)}};return c.value(f,QColor(140,150,255));};
  auto at=[&](int i){return QPointF(area.right()-area.width()*(n-1-i)/299.0,area.bottom()-area.height()*std::min(1.0,(*values_)[i]/top));};
  for(int i=1;i<n;i++){p.setPen(QPen(colour((*filters_)[i]),2));p.drawLine(at(i-1),at(i));}
  // Legend: mean load of each filter, skipping the second right after a change.
  QStringList order;QMap<QString,QPair<double,int>> mean;for(int i=1;i<n;i++){const QString& f=(*filters_)[i];if(f!=(*filters_)[i-1])continue;if(!order.contains(f))order<<f;mean[f].first+=(*values_)[i];mean[f].second++;}
  double x=area.left()+6;for(const auto& f:order){const QString t=QString("%1  %2%").arg(f).arg(mean[f].first/mean[f].second,0,'f',1);p.setPen(colour(f));p.drawText(QPointF(x,area.top()+13),t);x+=QFontMetrics(p.font()).horizontalAdvance(t)+18;}
 }
private:
 const QVector<double>* values_;const QVector<QString>* filters_;
};
MainWindow::MainWindow(QString configDir,QWidget* parent):QMainWindow(parent),audio_(std::make_unique<AudioEngine>()){
 meterClock_.start();
 if(configDir.isEmpty()){
  // V27.2: settings and profiles live in a fixed folder of the user, so every new version
  // (or a copy in another folder) opens with the same audio devices and options.
  // V27.11: the program is now Ham DSP Studio; move the old settings folder once (copy if it is in use).
  const QString docs=QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);userDir_=docs+"/Ham DSP Studio";
  if(!QFileInfo::exists(userDir_)&&QFileInfo::exists(docs+"/NR DSP Studio")&&!QDir().rename(docs+"/NR DSP Studio",userDir_)){
   for(const QString& sub:{QString("config"),QString("Perfis")}){QDir().mkpath(userDir_+"/"+sub);for(const auto& f:QDir(docs+"/NR DSP Studio/"+sub).entryInfoList(QDir::Files))QFile::copy(f.filePath(),userDir_+"/"+sub+"/"+f.fileName());}}
  configDir_=userDir_+"/config";QDir().mkpath(configDir_);QDir().mkpath(userDir_+"/Perfis");
  const QString app=QCoreApplication::applicationDirPath();
  if(!QFileInfo::exists(configDir_+"/session.json")&&QFileInfo::exists(app+"/config/session.json"))QFile::copy(app+"/config/session.json",configDir_+"/session.json");
  for(const auto& f:QDir(app+"/Presets").entryInfoList({"*.json"},QDir::Files))if(!QFileInfo::exists(userDir_+"/Perfis/"+f.fileName()))QFile::copy(f.filePath(),userDir_+"/Perfis/"+f.fileName());
 }else{configDir_=configDir;QDir().mkpath(configDir_);}
 loading_=true;restoreTheme();createParameters();build();resize(1120,760);refreshDevices();loading_=false;loadSession();applyControls();
 // V27.2: also save every 30 s when something changed, so a crash or a Windows shutdown keeps the settings.
 {auto* autosave=new QTimer(this);connect(autosave,&QTimer::timeout,this,[this]{const QByteArray now=settingsFingerprint();if(now!=autosaved_){autosaved_=now;saveSession();}});autosave->start(30000);autosaved_=settingsFingerprint();}
setLanguage(language_);applyTheme();savedProfileState_=settingsFingerprint();
 auto* timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this]{updateAudio();});timer->start(50);qApp->installEventFilter(this);refreshHelp();
}
MainWindow::~MainWindow(){qApp->removeEventFilter(this);if(settingsDialog_)delete settingsDialog_.data();audio_->stop();}
void MainWindow::closeEvent(QCloseEvent* e){if(settingsDialog_){auto* d=static_cast<GuardedSettings*>(settingsDialog_.data());d->permitClose={};d->close();}audio_->stop();updateRecording();saveSession();e->accept();}
QWidget* MainWindow::bind(const QString& key,QWidget* control,const QVariant& initial){
 control->setObjectName(key);controls_[key]=control;defaults_[key]=initial;setValue(key,initial);
 if(auto* n=qobject_cast<QDoubleSpinBox*>(control))connect(n,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,[this]{if(!loading_)applyControls();});
 if(auto* c=qobject_cast<QComboBox*>(control))connect(c,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{if(!loading_)applyControls();});
 if(auto* c=qobject_cast<QAbstractButton*>(control))connect(c,&QAbstractButton::toggled,this,[this,c]{if(c->property("foldBody").isValid()){auto* body=qobject_cast<QWidget*>(c->property("foldBody").value<QObject*>());if(body)body->setVisible(!c->isChecked());if(auto* arrow=qobject_cast<QToolButton*>(c))arrow->setArrowType(c->isChecked()?Qt::RightArrow:Qt::DownArrow);return;}if(!loading_)applyControls();});
 if(auto* c=qobject_cast<QSlider*>(control))connect(c,&QSlider::valueChanged,this,[this]{if(!loading_)applyControls();});
 if(auto* c=qobject_cast<QLineEdit*>(control))connect(c,&QLineEdit::editingFinished,this,[this]{if(!loading_)applyControls();});
 return control;
}
QVariant MainWindow::value(const QString& key)const {
 auto* w=controls_.value(key);if(!w)return {};
 if(auto* n=qobject_cast<QDoubleSpinBox*>(w))return n->value();
 if(auto* c=qobject_cast<QComboBox*>(w))return c->property("device").toBool()?QVariant(c->currentData(Qt::UserRole+1).toString()):c==driver_?QVariant(c->currentData().toString()):c->currentData();
 if(auto* c=qobject_cast<QAbstractButton*>(w))return c->isChecked();
 if(auto* c=qobject_cast<QSlider*>(w))return c->value();
 if(auto* c=qobject_cast<QLineEdit*>(w))return c->text();return {};
}
void MainWindow::setValue(const QString& key,const QVariant& v){
 auto* w=controls_.value(key);if(!w)return;QSignalBlocker block(w);
 if(auto* n=qobject_cast<QDoubleSpinBox*>(w))n->setValue(v.toDouble());
 else if(auto* c=qobject_cast<QComboBox*>(w)){int i=c->property("device").toBool()?c->findData(v.toString(),Qt::UserRole+1):c->findData(v);
  // A saved device of another driver: switch the driver, then look again.
  if(i<0&&c->property("device").toBool()&&driver_&&v.toString().contains(" | ")){const int k=driver_->findData(v.toString().section(" | ",0,0));if(k>=0){{QSignalBlocker bd(driver_);driver_->setCurrentIndex(k);}refreshDevices();i=c->findData(v.toString(),Qt::UserRole+1);}}
  c->setCurrentIndex(i>=0?i:0);if(c==driver_)refreshDevices();}
 else if(auto* c=qobject_cast<QAbstractButton*>(w))c->setChecked(v.toBool());
 else if(auto* c=qobject_cast<QSlider*>(w))c->setValue(v.toInt());
 else if(auto* c=qobject_cast<QLineEdit*>(w))c->setText(v.toString());
}
void MainWindow::createParameters(){
 auto add=[&](const char* key,const char* label,int mode,int id,double def,double min,double max,double step=1,int decimals=0,QStringList choices={},bool supported=true){params_.append({key,label,mode,id,def,min,max,step,decimals,choices,supported});};
 add("nr/taps","Taps",1,0,25,1,2048);add("nr/delay","Delay",1,1,7,1,2047);
 add("nr/gain","Gain ×10⁻⁶",1,2,145,1,1000);add("nr/leak","Leak ×10⁻³",1,3,13,1,1000);
 add("anf/enabled","ANF after NR",1,40,0,0,1);add("anf/taps","ANF Taps",1,41,64,1,2047);add("anf/delay","ANF Delay",1,42,16,1,2047);
 add("anf/gain","ANF Gain ×10⁻⁶",1,43,100,1,1000);add("anf/leak","ANF Leak ×10⁻³",1,44,100,1,1000);
 add("nr2/gainMethod","Gain Method",2,10,2,0,3,1,0,{"Linear","Log","Gamma","Trained"});
 add("nr2/npeMethod","NPE Method",2,11,1,0,2,1,0,{"OSMS","MMSE","NSTAT"});
 add("nr2/t1","T1",2,13,-3.6,-30,30,0.1,1);add("nr2/t2","T2",2,14,0.02,0,1,0.01,2);
 add("nr2/ae","AE Filter",2,12,1,0,1);add("nr2/post","Noise Post Processing",2,15,0,0,1);
 add("nr2/level","Level (%)",2,16,0.2,0,100,0.1,1);add("nr2/factor","Factor (%)",2,17,8.3,0,100,0.1,1);
 add("nr2/rate","Rate (s)",2,18,5.3,0.2,100,0.1,1);add("nr2/taper","Taper (%)",2,19,29,0,100);add("nr2/plus","NR2+ · 2.ª passagem (%)",2,20,70,0,100);add("nr2/plusWindow","NR2+ · janela",2,21,0,0,2,1,0,{"1024 (+21 ms)","2048 (+37 ms)","4096 (+80 ms)"});
 add("nr3/effect","Effect (%)",3,-1,100,0,100);add("nr3/inputGain","Fixed input gain (dB)",3,-1,0,-24,24,0.5,1);
 add("nr4/reduction","Reduction (dB)",4,-1,16,0,40,0.1,1);add("nr4/smoothing","Smoothing (%)",4,-1,39,0,100,0.1,1);
 add("nr4/whitening","Whitening (%)",4,-1,0,0,100,0.1,1);add("nr4/rescale","Profile rescale (dB)",4,-1,2,-20,20,0.1,1);
 add("nr4/threshold","SNR Threshold (unavailable)",4,-1,0,-20,40,0.1,1,{},false);
 add("nr4/algorithm","libspecbleach algorithm",4,-1,2,0,2,1,0,{"1 · Temporal","2 · NLM","3 · NLM + DFTT"});
 add("nr4/effect","Effect (%)",4,-1,100,0,100);
 add("nr5/model","Model",5,-1,1,0,3,1,0,{"Voice Standard","Voice Premium","CW Standard","CW Premium"});
 add("nr5/floor","Mask Floor (dB)",5,30,-55,-60,0,0.5,1);add("nr5/maxGain","Max Gain (dB)",5,31,19,0,24,0.1,1);
 add("nr5/alpha","Alpha",5,32,1.15,0,4,0.001,3);add("nr5/knee","Alpha Knee (dB)",5,33,10,0,40,0.1,1);
 add("nr5/tau","Tau (s)",5,34,2.25,0.05,30,0.05,3);add("nr5/attack","Smooth Attack (ms)",5,35,0,0,500,0.1,1);add("nr5/release","Smooth Release (ms)",5,36,0,0,500,0.1,1);
 add("nr6/model","Model",6,-1,1,0,3,1,0,{"Voice Standard","Voice Premium","CW Standard","CW Premium"});
 add("nr6/floor","Mask Floor (dB)",6,30,-55,-60,0,0.5,1);add("nr6/maxGain","Max Gain (dB)",6,31,6,0,24,0.1,1);
 add("nr6/alpha","Alpha",6,32,1.0,0,4,0.001,3);add("nr6/knee","Alpha Knee (dB)",6,33,10,0,40,0.1,1);
 add("nr6/tau","Tau (s)",6,34,2.25,0.05,30,0.05,3);add("nr6/attack","Smooth Attack (ms)",6,35,0,0,500,0.1,1);add("nr6/release","Smooth Release (ms)",6,36,0,0,500,0.1,1);
 add("nr6/preserve","Preservar voz (%)",6,50,45,0,90,1,0);add("nr6/voiceKnee","Zona de voz (dB)",6,51,12,3,30,0.5,1);add("nr6/normalizeAttack","Normalização rápida (ms)",6,52,120,0,1000,10,0);
 add("nr6/lowHz","Corte inferior (Hz)",6,53,80,0,500,10,0);add("nr6/highHz","Corte superior (Hz)",6,54,5000,1000,8000,100,0);
 add("nr6/highProtect","Proteção agudos (%)",6,55,25,0,90,5,0);add("nr6/highStart","Agudos desde (Hz)",6,56,2200,500,5000,100,0);
 add("nr6/spectralSmooth","Suavização espectral (%)",6,57,0,0,100,5,0);add("nr6/bass","Graves (dB)",6,58,0,-6,6,.5,1);add("nr6/treble","Agudos (dB)",6,59,0,-6,6,.5,1);
 add("nr6/memory","Memória (s)",6,37,3,0,60,1,0);add("nr6/effect","Efeito (%)",6,60,100,0,100);add("nr6/aligned","Máscara alinhada",6,61,1,0,1);


}
QWidget* MainWindow::number(const ParamDef& d){
 QWidget* control;
 if(!d.choices.isEmpty()){auto* c=new QComboBox;for(int i=0;i<d.choices.size();i++)c->addItem(tx(d.choices[i]),i+int(d.minimum));c->setProperty("sourceItems",d.choices);c->setMinimumWidth(135);c->setMaximumWidth(190);if(d.key=="auto/weak"||d.key=="auto/strong"){c->setMinimumWidth(56);c->setMaximumWidth(78);c->setProperty("compactNrChoice",true);}if(d.key=="nr5/model"||d.key=="nr6/model"){int longest=0;for(const auto& t:d.choices)longest=std::max(longest,c->fontMetrics().horizontalAdvance(tx(t)));c->setFixedWidth(longest+38);}c->setSizeAdjustPolicy(QComboBox::AdjustToContents);control=c;}
 else if(d.maximum==1&&d.minimum==0&&d.decimals==0){auto* c=caption(new QCheckBox,d.label);control=c;}
 else {auto* n=new Numeric;n->setRange(d.minimum,d.maximum);n->setDecimals(d.decimals);n->setSingleStep(d.step);if(d.key.endsWith("/memory"))n->setSpecialValueText(tx("Sem limite"));control=n;}
 bind(d.key,control,d.value);if(auto* c=qobject_cast<QCheckBox*>(control))c->setChecked(d.value!=0);
 control->setEnabled(d.supported);
 if(!d.supported)control->setToolTip(tx("Not exposed by this library API"));
 auto* group=new QWidget;auto* h=new QHBoxLayout(group);h->setContentsMargins(0,0,0,0);h->setSpacing(5);
 if(!qobject_cast<QCheckBox*>(control)){auto* label=textLabel(d.label);label->setMaximumWidth(145);h->addWidget(label);}
 h->addWidget(control,0,Qt::AlignVCenter);group->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Preferred);return group;
}
void MainWindow::build(){
 setWindowTitle(tx("Ham DSP Studio · %1 · compilado %2").arg(nrVersion(),nrBuildStamp()));setMinimumSize(600,360);auto* mainGrip=new QSizeGrip(this);mainGrip->setObjectName("mainResizeGrip");mainGrip->setFixedSize(22,22);mainGrip->setToolTip(tx("Arrastar para redimensionar a janela."));mainGrip->show();
 auto* root=new MaterialSurface;root->setObjectName("root");auto* layout=new QVBoxLayout(root);layout->setContentsMargins(10,8,10,8);layout->setSpacing(6);setCentralWidget(root);
 auto* callsign=new QLabel("CT2FRQ");callsign->setObjectName("callsign");auto* brand=new QWidget;auto* brandLayout=new QHBoxLayout(brand);brandLayout->setContentsMargins(0,0,0,0);brandLayout->setSpacing(7);auto* title=new QLabel("HAM DSP STUDIO");title->setObjectName("title");brandLayout->addWidget(title);version_=new QLabel;version_->setObjectName("versionLabel");version_->setTextFormat(Qt::RichText);connect(version_,&QLabel::linkActivated,this,[](const QString& link){QDesktopServices::openUrl(QUrl(link));});brandLayout->addWidget(version_,0,Qt::AlignBottom);
 auto* transport=new QWidget;auto* header=new QHBoxLayout(transport);header->setContentsMargins(0,0,0,0);header->setSpacing(6);state_=textLabel("Stopped");state_->setObjectName("engineState");header->addWidget(state_);
 auto* refresh=new QToolButton;refresh->setText("↻");refresh->setToolTip(tx("Refresh devices"));refresh->setProperty("sourceTooltip","Refresh devices");connect(refresh,&QToolButton::clicked,this,[this]{if(audio_->running()){status_->setText(tx("Parar o áudio para procurar dispositivos novos."));return;}audio_->rescanDevices();refreshDevices();});header->addWidget(refresh);
 start_=button("Start audio");start_->setObjectName("startAudio");connect(start_,&QPushButton::clicked,this,[this]{startStop();});header->addWidget(start_);
 auto* settings=new QToolButton;settings->setText("⚙");settings->setObjectName("settingsButton");settings->setToolTip(tx("Settings"));settings->setProperty("sourceTooltip","Settings");connect(settings,&QToolButton::clicked,this,[this]{showSettings();});header->addWidget(settings);layout->addWidget(new StudioHeader(callsign,brand,transport));
 // Gain controls now live in the left rail of each visualization.
 auto* routeHeader=new FlowLayout(nullptr,6);
 routesToggle_=new QToolButton;routesToggle_->setObjectName("routesToggle");routesToggle_->setText(tx("Audio configuration"));routesToggle_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);routesToggle_->setCheckable(true);routesToggle_->setChecked(true);routesToggle_->setArrowType(Qt::DownArrow);routeHeader->addWidget(routesToggle_);
 metrics_=new QLabel;metrics_->setObjectName("metrics");metrics_->setMinimumWidth(170);routeHeader->addWidget(metrics_);
 auto* latencyLimit=new Numeric;latencyLimit->setRange(50,2000);latencyLimit->setDecimals(0);latencyLimit->setSingleStep(10);latencyLimit->setSuffix(" ms");latencyLimit->setToolTip(tx("Limiar do aviso de latência estimada. Não altera o áudio."));bind("ui/latencyWarning",latencyLimit,250);routeHeader->addWidget(latencyLimit);
 record_=new QToolButton;record_->setObjectName("recordAudio");record_->setProperty("settingsSection","recording");record_->setText("REC");QPixmap dot(16,16);dot.fill(Qt::transparent);{QPainter painter(&dot);painter.setRenderHint(QPainter::Antialiasing);painter.setBrush(QColor("#ff3434"));painter.setPen(Qt::NoPen);painter.drawEllipse(2,2,12,12);}QIcon recordIcon(dot);recordIcon.addPixmap(dot,QIcon::Disabled);record_->setIcon(recordIcon);record_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);record_->setToolTip(tx("Iniciar gravação WAV. Escolher IN, OUT ou ambos nas Definições → Gravação."));connect(record_,&QToolButton::clicked,this,[this]{toggleRecording();});routeHeader->addWidget(record_);
 recordPause_=new QToolButton;recordPause_->setObjectName("recordPause");recordPause_->setProperty("settingsSection","recording");recordPause_->setText(tx("Pausa"));recordPause_->setToolTip(tx("Pausar ou continuar a gravação nos mesmos ficheiros."));connect(recordPause_,&QToolButton::clicked,this,[this]{auto& r=audio_->recorder();r.pause(!r.paused());updateRecording();});routeHeader->addWidget(recordPause_);
 recordStop_=new QToolButton;recordStop_->setObjectName("recordStop");recordStop_->setProperty("settingsSection","recording");recordStop_->setText("Stop");recordStop_->setToolTip(tx("Finalizar os ficheiros WAV; não para a receção."));connect(recordStop_,&QToolButton::clicked,this,[this]{audio_->recorder().stop();updateRecording();});routeHeader->addWidget(recordStop_);
 auto* chainVisible=caption(new QCheckBox,"Signal path");bind("visual/showChain",chainVisible,true);routeHeader->addWidget(chainVisible);layout->addLayout(routeHeader);
 routes_=new QWidget;routes_->setObjectName("audioRoutes");auto* routeRows=new QVBoxLayout(routes_);routeRows->setContentsMargins(0,0,0,0);routeRows->setSpacing(6);auto* exclusive=new QCheckBox;exclusive->setToolTip(tx("WASAPI exclusivo: pode reduzir a latência se o dispositivo suportar o formato. Pode impedir outras aplicações de usar o mesmo dispositivo; VAC pode não suportar."));bind("audio/exclusive",exclusive,false);routeRows->addWidget(caption(exclusive,"WASAPI exclusivo (opcional)"));auto* routeOptions=new QWidget;auto* routeFlow=new FlowLayout(routeOptions);auto* bufferOptions=new QWidget;auto* bufferFlow=new FlowLayout(bufferOptions);
 auto combo=[&](const QString& key,const QString& label,const QList<QPair<QString,QVariant>>& options,QVariant def)->QComboBox*{
   auto* group=new QWidget;auto* h=new QHBoxLayout(group);h->setContentsMargins(0,0,0,0);h->setSpacing(4);h->addWidget(textLabel(label));auto* c=new QComboBox;
   for(const auto& o:options)c->addItem(tx(o.first),o.second);bind(key,c,def);h->addWidget(c,1);if(key.endsWith("Device")||key=="audio/driver")routeRows->addWidget(group);else if(key=="audio/buffer"||key=="audio/prefill")bufferFlow->addWidget(group);else routeFlow->addWidget(group);return c;
 };
 driver_=combo("audio/driver","Driver",{},QString());driver_->setToolTip(tx("Primeiro o driver; as listas de entrada e saída mostram só os dispositivos dele. WASAPI é o recomendado."));connect(driver_,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{if(loading_)return;refreshDevices();applyControls();});
 input_=combo("audio/inputDevice","Input",{},QString());input_->setProperty("device",true);input_->setMinimumContentsLength(28);input_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);input_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
 output_=combo("audio/outputDevice","Output",{},QString());output_->setProperty("device",true);output_->setMinimumContentsLength(28);output_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);output_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
 combo("audio/rate","Sample rate",{{"16000 Hz · AF ≤ 6 kHz",16000},{"32000 Hz · AF ≤ 10 kHz",32000},{"48000 Hz",48000},{"96000 Hz",96000}},48000);
 combo("audio/buffer","Buffer",{{"64",64},{"128",128},{"256",256},{"512",512},{"1024",1024}},256);
 combo("audio/prefill","Initial queue",{{"128",128},{"256",256},{"512",512},{"1024",1024},{"2048",2048},{"4096",4096}},1024);
 for(const auto& key:{"audio/monoInput","audio/monoOutput"}){auto* c=caption(new QCheckBox,QString(key).endsWith("Input")?"Mono input":"Mono output");bind(key,c,false);routeFlow->addWidget(c);}
 routeRows->addWidget(routeOptions);routeRows->addWidget(bufferOptions);
 // Routes are placed inside the scrollable body; gains and the arrow stay outside.
 connect(routesToggle_,&QToolButton::toggled,this,[this](bool expanded){routes_->setVisible(expanded);routesToggle_->setArrowType(expanded?Qt::DownArrow:Qt::RightArrow);});

 auto* scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);scroll->setMinimumHeight(70);
 auto* body=new MaterialSurface;body->setObjectName("body");auto* v=new QVBoxLayout(body);v->setContentsMargins(0,0,4,0);v->setSpacing(7);
 auto* displayControls=new QWidget;displayControls->setProperty("settingsSection","visual/monitors");auto* displayFlow=new FlowLayout(displayControls);
 auto visualCombo=[&](const QString& key,const QString& label,const QStringList& names,const QList<QVariant>& data,QVariant def){auto* w=new QWidget;auto* h=new QHBoxLayout(w);h->setContentsMargins(0,0,0,0);h->setSpacing(4);h->addWidget(textLabel(label));auto* c=new QComboBox;for(int i=0;i<names.size();i++)c->addItem(tx(names[i]),data.value(i,i));c->setProperty("sourceItems",names);bind(key,c,def);h->addWidget(c);if(key=="visual/mode"||key=="visual/range")displayFlow->addWidget(w);else{w->setParent(this);w->hide();}};
 visualCombo("visual/mode","View",{"Oscilloscope","Audio FFT","AF Panadapter","Frequency bars","Amplitude envelope","Audio waterfall","VU analógico","VU digital"},{0,1,2,3,4,5,6,7},3);
 visualCombo("visual/fft","FFT",{"1024","2048","4096","8192"},{1024,2048,4096,8192},4096);
 visualCombo("visual/window","Window",{"Hann","Hamming","Blackman","Rectangular"},{0,1,2,3},0);
 visualCombo("visual/amplitudeZoom","Amplitude zoom",{"1x","2x","4x","8x"},{1,2,4,8},1);controls_["visual/amplitudeZoom"]->parentWidget()->setObjectName("amplitudeZoomControls");

 v->addWidget(routes_);chain_=new ChainWidget;v->addWidget(chain_);v->addWidget(displayControls);
 visualCombo("visual/layout","Monitors",{"Output only","Input and output","Só entrada","Ocultar"},{0,1,2,3},1);
 visualCombo("visual/channel","Channel",{"Mono (L+R)/2","Left","Right"},{0,1,2},0);
 visualCombo("visual/range","Range",{"1 kHz","2 kHz","3 kHz","4 kHz","5 kHz","6 kHz","7 kHz","8 kHz","9 kHz","10 kHz","Nyquist · diagnostics"},{1000,2000,3000,4000,5000,6000,7000,8000,9000,10000,0},4000);
 visualPair_=new QSplitter(Qt::Horizontal);visualPair_->setObjectName("visualPair");visualPair_->setChildrenCollapsible(false);
 auto visualBox=[&](const QString& title,ScopeWidget*& plot,bool input){
   auto* box=new QWidget;auto* row=new QVBoxLayout(box);row->setContentsMargins(0,0,0,0);row->setSpacing(0);plot=new ScopeWidget;plot->setMonitorTitle(tx(title));plot->setProperty("monitorTitle",title);row->addWidget(plot);visualPair_->addWidget(box);
   plot->setOutputSide(!input);bind(input?"audio/inputGain":"audio/outputGain",plot->gainSlider(),0);
   bind(input?"visual/peakInput":"visual/peakOutput",plot->peakButton(),false);
   if(input)gainIn_=plot->gainSlider();else gainOut_=plot->gainSlider();
   connect(plot,&ScopeWidget::settingsRequested,this,[this](const QString& section){showSettings(section);});
   connect(plot,&ScopeWidget::visualModeRequested,this,[this](int mode){setValue("visual/mode",mode);applyControls();});connect(plot,&ScopeWidget::notchRequested,this,[this](double hz){int slot=0;for(int i=1;i<=4;i++)if(value(QString("notch/f%1").arg(i)).toDouble()<=0){slot=i;break;}if(!slot){slot=notchNext_;notchNext_=notchNext_%4+1;}setValue(QString("notch/f%1").arg(slot),std::round(hz));setValue("notch/manual",true);applyControls();status_->setText(tx("Notch %1 em %2 Hz").arg(slot).arg(std::round(hz)));});connect(plot,&ScopeWidget::notchClearRequested,this,[this]{for(int i=1;i<=4;i++)setValue(QString("notch/f%1").arg(i),0);applyControls();});
   connect(plot,&ScopeWidget::monitorLayoutRequested,this,[this](int mode){setValue("visual/layout",mode);applyControls();});
   connect(plot,&ScopeWidget::visualHeightChanged,this,[this](int height){setValue("visual/height",height);applyControls();});
   connect(plot,&ScopeWidget::visualWidthChanged,this,[this,box](int requested){if(visualPair_->orientation()!=Qt::Horizontal||!inputVisualBox_->isVisible()||!outputVisualBox_->isVisible())return;int total=visualPair_->width()-visualPair_->handleWidth();if(total<480)return;int width=std::clamp(requested,240,total-240);visualPair_->setSizes(box==inputVisualBox_?QList<int>{width,total-width}:QList<int>{total-width,width});});
   return box;
 };
 inputVisualBox_=visualBox("Input · before manual gain",scopeIn_,true);outputVisualBox_=visualBox("Output · sent to device",scope_,false);scope_->setObjectName("audioVisual");scopeIn_->setObjectName("audioVisualInput");gainArea_=visualPair_;
 scopeIn_->setProperty("sourceTooltip","Input before gain. Frequency axes match the output. Time traces are not round-trip aligned.");scope_->setProperty("sourceTooltip","Actual device output after gain and clipping. The selected frequency range applies independently to each monitor.");v->addWidget(visualPair_);
 visualCombo("visual/barStyle","Barras",{"Lisas","Quadrados","Segmentos"},{0,1,2},2);
 auto* gradient=caption(new QCheckBox,"Cores por nível");bind("visual/barGradient",gradient,true);gradient->setParent(this);gradient->hide();
 auto* barAuto=caption(new QCheckBox,"Cores automáticas");bind("visual/barAuto",barAuto,true);barAuto->setParent(this);barAuto->hide();
 auto* waterAuto=caption(new QCheckBox,"Waterfall automático");bind("visual/waterAuto",waterAuto,true);waterAuto->setParent(this);waterAuto->hide();
 auto* nrContent=new QWidget;auto* nrLayout=new QVBoxLayout(nrContent);nrLayout->setContentsMargins(0,0,0,0);nrLayout->setSpacing(6);
 auto* filterHeader=new QHBoxLayout;auto* filterActions=new QWidget;filterActions->setObjectName("filterActions");auto* filterFlow=new FlowLayout(filterActions,14);filterHeader->addWidget(filterActions,1);tabs_=new NrTabBar;tabs_->setObjectName("nrTabs");tabs_->setExpanding(false);tabs_->setUsesScrollButtons(false);tabs_->setElideMode(Qt::ElideNone);for(const auto& name:{"OFF","AUTO","NR","NR2","NR3","NR4","NR5","NR5+"})tabs_->addTab(name);filterFlow->addWidget(tabs_);auto* nrDefaults=button("Defaults");nrDefaults->setObjectName("defaults/nr");connect(nrDefaults,&QPushButton::clicked,this,[this]{resetNrPage();});filterHeader->addWidget(nrDefaults,0,Qt::AlignTop);nrLayout->addLayout(filterHeader);
 parameters_=new CompactStack;parameters_->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);parameters_->setObjectName("nrParameters");
 for(int m=0;m<7;m++){
   auto* page=new QWidget;page->setObjectName("parameters/"+QString::number(m));auto* p=new QVBoxLayout(page);p->setContentsMargins(0,0,0,0);p->setSpacing(5);p->setAlignment(Qt::AlignTop);
   if(m==6){
     // V27.5: NR5+ controls in three groups. The advanced ones change little and stay folded.
     auto groupOf=[&](const QString& title,const QStringList& keys){auto* box=new QWidget;auto* v=new QVBoxLayout(box);v->setContentsMargins(0,0,0,0);v->setSpacing(3);auto* t=textLabel(title);t->setStyleSheet("font-weight:600;");v->addWidget(t);auto* w=new QWidget;auto* fl=new FlowLayout(w,10);for(const auto& k:keys)for(const auto& d:params_)if(d.mode==6&&d.key==k)fl->addWidget(number(d));v->addWidget(w);return box;};
     p->addWidget(groupOf("Básico",{"nr6/model","nr6/floor","nr6/memory","nr6/normalizeAttack","nr6/effect","nr6/aligned"}));
     p->addWidget(groupOf("Voz e tom",{"nr6/preserve","nr6/voiceKnee","nr6/highProtect","nr6/highStart","nr6/lowHz","nr6/highHz","nr6/bass","nr6/treble"}));
     auto* showAdvanced=caption(new QCheckBox,"Mostrar controlos avançados (mudam pouco o som)");bind("ui/nr6Advanced",showAdvanced,false);p->addWidget(showAdvanced);
     auto* advanced=groupOf("Avançado",{"nr6/maxGain","nr6/alpha","nr6/knee","nr6/tau","nr6/attack","nr6/release","nr6/spectralSmooth"});advanced->setObjectName("nr6/advancedGroup");p->addWidget(advanced);advanced->setVisible(false);
     connect(showAdvanced,&QCheckBox::toggled,advanced,&QWidget::setVisible);
   }else{
   auto* fields=new QWidget;auto* flow=new FlowLayout(fields,10);for(const auto& d:params_)if(d.mode==m)flow->addWidget(number(d));p->addWidget(fields);
   }
   if(m==3){
     auto* model=new QComboBox;model->addItem(tx("Standard (built in)"),0);model->addItem(tx("External model"),1);model->addItem("Pequeno (moderno)",2);model->addItem("Grande (moderno)",3);model->setProperty("sourceItems",QStringList{"Standard (built in)","External model","Pequeno (moderno)","Grande (moderno)"});bind("nr3/model",model,0);
     auto* file=new QLineEdit;file->setReadOnly(true);bind("nr3/file",file,QString());auto* select=button("Choose model…");select->setObjectName("nr3/chooseModel");
     auto* r=new QHBoxLayout;r->addWidget(model);r->addWidget(file,1);r->addWidget(select);p->addLayout(r);
     connect(select,&QPushButton::clicked,this,[this]{if(audio_->running())return;QString path=QFileDialog::getOpenFileName(this,tx("Choose model…"),{},"RNNoise (*.txt *.bin *.rnn);;All files (*)");if(path.isEmpty())return;QFile f(path);if(!f.open(QIODevice::ReadOnly))return;if(f.size()>16*1024*1024){status_->setText("Modelo maior que 16 MiB.");return;}QByteArray data=f.readAll();if(data.size()>16*1024*1024){status_->setText(tx("Invalid profile"));return;}RnnoiseBridge validate;if(!validate.open((QCoreApplication::applicationDirPath()+"/rnnoise.dll").toUtf8().toStdString(),value("audio/rate").toInt(),path.toUtf8().toStdString())){status_->setText(QString::fromStdString(validate.lastError()));return;}
 QString name=QString::fromLatin1(QCryptographicHash::hash(data,QCryptographicHash::Sha256).toHex().left(16))+".rnn";QString dir=QCoreApplication::applicationDirPath()+"/models";QDir().mkpath(dir);QSaveFile out(dir+"/"+name);if(out.open(QIODevice::WriteOnly)){out.write(data);if(out.commit()){setValue("nr3/file","models/"+name);setValue("nr3/model",1);applyControls();}}});
     auto* modelStatus=new QLabel;modelStatus->setObjectName("nr3/modelStatus");modelStatus->setWordWrap(true);p->addWidget(modelStatus);
   }
   if(m==6){
     // Starting points measured with clean speech plus noise; every value stays editable.
     auto* presets=new QWidget;auto* presetFlow=new FlowLayout(presets,8);presetFlow->addWidget(textLabel("Pontos de partida"));
     struct Nr6Preset{const char* name;const char* label;const char* tip;QList<QPair<QString,double>> values;};
     const QList<Nr6Preset> list={
      {"weak","Sinal fraco","Máxima limpeza para sinais ao nível do ruído.",{{"nr6/normalizeAttack",120},{"nr6/preserve",20},{"nr6/highProtect",10},{"nr6/floor",-55},{"nr6/effect",100}}},
      {"normal","Equilibrado","Bom compromisso entre limpeza e naturalidade.",{{"nr6/normalizeAttack",120},{"nr6/preserve",20},{"nr6/highProtect",10},{"nr6/floor",-30},{"nr6/effect",100}}},
      {"natural","Natural","Para sinais médios e fortes: deixa um pouco do som original.",{{"nr6/normalizeAttack",120},{"nr6/preserve",0},{"nr6/highProtect",0},{"nr6/floor",-18},{"nr6/effect",90}}}};
     for(const auto& preset:list){auto* b=button(preset.label);b->setObjectName(QString("nr6/preset/")+preset.name);b->setToolTip(tx(preset.tip));const auto values=preset.values;
      connect(b,&QPushButton::clicked,this,[this,values]{loading_=true;for(const auto& v:values)setValue(v.first,v.second);loading_=false;applyControls();});presetFlow->addWidget(b);}
     p->addWidget(presets);
     p->addWidget(textLabel("O NR5+ é o NR5 do Thetis melhorado: a rede é a mesma, com mais controlos. Mais preservação, menos efeito ou mais equalização pode subir o ruído residual."));
   }
   if(m==2)p->addWidget(textLabel("Este é o NR2+: o NR2 do Thetis com duas passagens. A segunda limpa o ruído que a primeira deixa nas pausas. Em \"NR2+ · 2.ª passagem\" escolhes a intensidade; 0 % desliga-a e fica o NR2 original."));
   if(m==4)p->addWidget(textLabel("Algorithms 1–3 are Temporal / NLM / NLM+DFTT in this API. Rescale adjusts noise-profile power; SNR Threshold is not exposed."));
   parameters_->addWidget(page);
 }
 // Input control is optional. Detector operates before AGC and before NR.
 auto* inputContent=new QWidget;inputContent->setObjectName("inputControls");auto* iv=new QVBoxLayout(inputContent);iv->setContentsMargins(0,0,0,0);iv->setSpacing(6);auto* agcHeader=new QHBoxLayout;auto* agcEnabled=caption(new QCheckBox,"AGC WDSP");bind("agc/enabled",agcEnabled,false);agcHeader->addWidget(agcEnabled);agcHeader->addStretch();iv->addLayout(agcHeader);auto* agcDetails=new QWidget;agcDetails->setObjectName("agcDetails");auto* ad=new QVBoxLayout(agcDetails);ad->setContentsMargins(0,0,0,0);ad->setSpacing(6);iv->addWidget(agcDetails);
 auto* ifields=new QWidget;auto* inf=new FlowLayout(ifields,10);
 const QList<ParamDef> idefs={
 {"audio/bandwidth","AF low-pass",0,-1,10000,0,3,1,0,{"Off","2.9 kHz","6 kHz","10 kHz"}},
 {"agc/enabled","AGC WDSP",0,-1,0,0,1,1,0,{}},
 {"agc/position","NR position",0,-1,1,0,1,1,0,{"Pre-AGC","Post-AGC"}},
 {"agc/target","AGC target (dBFS)",0,-1,-18,-40,-6,1,0,{}},
 {"agc/boost","AGC max boost (dB)",0,-1,0,0,24,1,0,{}},
 {"agc/threshold","Gain limit threshold (dBFS)",0,-1,-55,-90,-20,1,0,{}},
 {"agc/attack","AGC attack (ms)",0,-1,1,0.5,10,0.5,1,{}},
 {"agc/release","AGC release (ms)",0,-1,250,20,3000,10,0,{}},{"agc/slope","Slope (dB)",0,-1,0,0,20,1,0,{}},{"agc/hang","Hang (ms)",0,-1,0,0,5000,50,0,{}},{"agc/hangThreshold","Limiar Hang (%)",0,-1,25,0,100,1,0,{}},{"agc/fixed","Ganho fixo (dB)",0,-1,0,-20,120,1,0,{}}};
 for(auto d:idefs){if(d.key=="agc/enabled")continue;if(d.key=="audio/bandwidth"){auto* group=new QWidget;auto* row=new QHBoxLayout(group);row->setContentsMargins(0,0,0,0);row->addWidget(textLabel(d.label));auto* c=new QComboBox;c->addItem("Off",0);c->addItem("2.9 kHz",2900);c->addItem("6 kHz",6000);c->addItem("10 kHz",10000);bind(d.key,c,10000);row->addWidget(c);inf->addWidget(group);}else inf->addWidget(number(d));}
 auto* agcPreset=new QWidget;auto* ap=new QHBoxLayout(agcPreset);ap->setContentsMargins(0,0,0,0);auto* strategy=new QComboBox;strategy->addItem("Manual (atual)",0);strategy->addItem("Fast",1);strategy->addItem("Slow",2);strategy->addItem("Auto (adaptativo)",3);strategy->addItem("Long",4);strategy->addItem("Medium",5);strategy->addItem("Fixed",6);strategy->addItem("Custom",7);bind("agc/strategy",strategy,0);ap->addWidget(textLabel("Modo AGC"));ap->addWidget(strategy);ap->addWidget(textLabel("Ganho máximo (dB)"));auto* top=new QSlider(Qt::Horizontal);top->setRange(0,120);top->setSingleStep(1);top->setMinimumWidth(80);top->setMaximumWidth(240);bind("agc/top",top,0);ap->addWidget(top,1);auto* topValue=new QLabel("0 dB");topValue->setObjectName("agcTopValue");ap->addWidget(topValue);ad->addWidget(agcPreset);
 ad->addWidget(ifields);inputAgcGain_=new QLabel;inputAgcGain_->setWordWrap(true);ad->addWidget(inputAgcGain_);ad->addWidget(textLabel("AGC is software. A clipped radio/VAC input cannot be repaired. Zero boost attenuates strong signals without raising weak noise."));
 auto* autoFields=new QWidget;autoFields->setObjectName("autoSelectionRow");auto* af=new FlowLayout(autoFields,10);auto* detectionFields=new QWidget;detectionFields->setObjectName("autoDetectionRow");auto* df=new FlowLayout(detectionFields,10);
 const QList<ParamDef> adefs={{"auto/method","Detection method",0,-1,2,0,2,1,0,{"Fixed threshold","Adaptive","Sinal/ruído"}},{"auto/snr","Sinal forte acima de (dB)",0,-1,15,4,40,0.5,1,{}},{"auto/margin","Signal above noise (dB)",0,-1,10,1,30,0.5,1,{}},{"auto/noiseMs","Noise tracking (ms)",0,-1,3000,500,30000,100,0,{}},{"auto/smoothing","Detector smoothing (ms)",0,-1,100,10,1000,10,0,{}},{"auto/enabled","AUTO NR",0,-1,0,0,1,1,0,{}},{"auto/weak","Weak signal",0,-1,6,1,6,1,0,{"NR","NR2","NR3","NR4","NR5","NR5+"}},{"auto/strong","Strong signal",0,-1,2,1,6,1,0,{"NR","NR2","NR3","NR4","NR5","NR5+"}},{"auto/threshold","Switch above (dBFS RMS)",0,-1,-24,-80,-3,1,0,{}},{"auto/hysteresis","Hysteresis (dB)",0,-1,4,0.5,20,0.5,1,{}},{"auto/attack","Switch attack (ms)",0,-1,25,0,2000,5,0,{}},{"auto/release","Return delay (ms)",0,-1,350,20,5000,10,0,{}},{"auto/fade","Crossfade (ms)",0,-1,40,10,500,5,0,{}}};
 for(const QString& key:{"auto/enabled","auto/weak","auto/strong","auto/hysteresis","auto/attack","auto/release","auto/fade"})for(const auto& d:adefs)if(d.key==key)af->addWidget(number(d));
 for(const QString& key:{"auto/method","auto/snr","auto/margin","auto/threshold","auto/noiseMs","auto/smoothing"})for(const auto& d:adefs)if(d.key==key)df->addWidget(number(d));
 auto* autoPage=new QWidget;autoPage->setObjectName("parameters/7");auto* av=new QVBoxLayout(autoPage);av->setContentsMargins(0,0,0,0);av->setSpacing(6);av->setAlignment(Qt::AlignTop);av->addWidget(autoFields);av->addWidget(detectionFields);
{auto* meter=new AutoLevelMeter;meter->setObjectName("autoMeter");meter->moved=[this](double above){if(value("auto/method").toInt()!=2)return;setValue("auto/snr",std::round(std::clamp(above,4.0,40.0)*2)/2);applyControls();};av->addWidget(meter);autoMeter_=meter;}
 autoState_=new QLabel;autoState_->setObjectName("autoState");autoState_->setWordWrap(true);av->addWidget(autoState_);

 auto* autoHelp=textLabel("OFF bypasses NR. Click a filter for manual processing, or AUTO to resume automatic switching. While AUTO runs, NR tabs only open settings.");autoHelp->setObjectName("autoHelp");av->addWidget(autoHelp);
 auto* relearn=button("Relearn noise");relearn->setObjectName("relearnNoise");relearn->setToolTip(tx("Rebuild the noise reference from incoming audio. Use a pause with real background noise; digital silence cannot calibrate the radio noise."));connect(relearn,&QPushButton::clicked,this,[this]{audio_->relearnNoise();});relearn->setProperty("prominentAction",true);filterFlow->addWidget(relearn);
 parameters_->addWidget(autoPage);
 auto* inputReset=button("Defaults");inputReset->setObjectName("defaults/input");connect(inputReset,&QPushButton::clicked,this,[this]{loading_=true;for(auto k:defaults_.keys())if(k.startsWith("agc/"))setValue(k,defaults_[k]);loading_=false;applyControls();});agcHeader->addWidget(inputReset,0,Qt::AlignTop);auto* inputCard=card(inputContent);inputCard->setProperty("functionKey","agc");inputCard->setProperty("panelKey","agc");addFoldButton("agc",agcHeader,agcDetails);
 connect(tabs_,&QTabBar::currentChanged,this,[this](int i){selectMode(i==1?7:(i>1?i-1:0));});connect(tabs_,&QTabBar::tabBarClicked,this,[this](int i){clickNrTab(i,tabs_->clickedSelectedTab());});nrLayout->addWidget(parameters_);auto* nrCard=card(nrContent);nrCard->setProperty("functionKey","nr");nrCard->setProperty("nrPanel",true);nrCard->setProperty("panelKey","nr");addFoldButton("nr",filterHeader,parameters_);
 {// V27.6: notch before every filter, as in Thetis: automatic (ANF) and manual (right-click on the spectrum).
  auto* content=new QWidget;auto* nv=new QVBoxLayout(content);nv->setContentsMargins(0,0,0,0);auto* nh=new QHBoxLayout;
  auto* autoOn=caption(new QCheckBox,"Notch automático (ANF)");bind("notch/auto",autoOn,false);nh->addWidget(autoOn);
  auto* manualOn=caption(new QCheckBox,"Notches manuais");bind("notch/manual",manualOn,true);nh->addWidget(manualOn);
  auto* status=new QLabel;status->setObjectName("notchStatus");nh->addWidget(status,1);
  auto* clear=button("Limpar notches");clear->setObjectName("notch/clear");connect(clear,&QPushButton::clicked,this,[this]{for(int i=1;i<=4;i++)setValue(QString("notch/f%1").arg(i),0);applyControls();});nh->addWidget(clear,0,Qt::AlignTop);
  auto* reset=button("Defaults");reset->setObjectName("defaults/notch");connect(reset,&QPushButton::clicked,this,[this]{loading_=true;for(const auto& key:defaults_.keys())if(key.startsWith("notch/"))setValue(key,defaults_[key]);loading_=false;applyControls();});nh->addWidget(reset,0,Qt::AlignTop);nv->addLayout(nh);
  auto* body=new QWidget;auto* bv=new QVBoxLayout(body);bv->setContentsMargins(0,0,0,0);bv->setSpacing(4);
  auto* af=new QWidget;auto* aflow=new FlowLayout(af,10);
  const QList<ParamDef> adefs={{"notch/taps","ANF Taps",0,-1,64,8,1024,1,0,{}},{"notch/delay","ANF Delay",0,-1,50,1,512,1,0,{}},{"notch/gain","ANF Gain ×10⁻⁶",0,-1,100,1,1000,1,0,{}},{"notch/leak","ANF Leak ×10⁻³",0,-1,100,1,1000,1,0,{}}};
  for(const auto& d:adefs)aflow->addWidget(number(d));bv->addWidget(af);
  auto* mf=new QWidget;auto* mflow=new FlowLayout(mf,10);
  for(int i=1;i<=4;i++){mflow->addWidget(number({QString("notch/f%1").arg(i).toUtf8().constData(),QString("Notch %1 (Hz)").arg(i).toUtf8().constData(),0,-1,0,0,20000,1,0,{}}));mflow->addWidget(number({QString("notch/w%1").arg(i).toUtf8().constData(),"Largura (Hz)",0,-1,60,5,500,5,0,{}}));}
  bv->addWidget(mf);bv->addWidget(textLabel("Botão direito no espetro ou nas barras para pôr um notch nessa frequência. 0 Hz = notch desligado."));
  nv->addWidget(body);addFoldButton("notch",nh,body);auto* notchCard=card(content);notchCard->setProperty("functionKey","notch");notchCard->setProperty("panelKey","notch");v->addWidget(notchCard);
 }
 {// V27.8: predictive blanker for repetitive clicks, with a report of every rhythm found.
  auto* content=new QWidget;auto* bv=new QVBoxLayout(content);bv->setContentsMargins(0,0,0,0);auto* bh=new QHBoxLayout;
  auto* on=caption(new QCheckBox,"NB adaptativo (impulsos repetitivos)");bind("nb/enabled",on,false);bh->addWidget(on);
  auto* status=new QLabel;status->setObjectName("nbStatus");status->setWordWrap(true);bh->addWidget(status,1);bv->addLayout(bh);
  auto* body=new QWidget;auto* bl=new QVBoxLayout(body);bl->setContentsMargins(0,0,0,0);auto* fw=new QWidget;auto* fl=new FlowLayout(fw,10);
  fl->addWidget(number({"nb/threshold","Sensibilidade (dB acima do normal)",0,-1,12,10,30,1,0,{}}));fl->addWidget(number({"nb/width","Largura do corte (ms, 0 = automática)",0,-1,0,0,10,0.5,1,{}}));bl->addWidget(fw);
  auto* log=new QLabel;log->setObjectName("nbLog");log->setWordWrap(true);bl->addWidget(log);
  bl->addWidget(textLabel("Procura estalidos que se repetem com ritmo certo (cercas elétricas, faíscas, fontes comutadas: de 0,7 a 66 por segundo), prevê o próximo e corta só esse instante, preenchendo o buraco com a continuação do som. Só olha para a banda que o rádio deixa passar, medida sozinha no espetro da entrada."));
  bv->addWidget(body);addFoldButton("nb",bh,body);auto* nbCard=card(content);nbCard->setProperty("functionKey","nb");nbCard->setProperty("panelKey","nb");v->addWidget(nbCard);
 }
 {// V27.7: SSB tuning correction, from the audio alone.
  auto* content=new QWidget;auto* tv=new QVBoxLayout(content);tv->setContentsMargins(0,0,0,0);auto* th=new QHBoxLayout;
  auto* tuneOn=caption(new QCheckBox,"Sintonia SSB");bind("tune/enabled",tuneOn,false);th->addWidget(tuneOn);
  auto* status=new QLabel;status->setObjectName("tuneStatus");status->setWordWrap(true);th->addWidget(status,1);tv->addLayout(th);
  auto* body=new QWidget;auto* tflow=new FlowLayout(body,10);
  tflow->addWidget(number({"tune/method","Correção",0,-1,2,1,2,1,0,{"Manual","Automática"}}));
  tflow->addWidget(number({"tune/manual","Deslocamento manual (Hz)",0,-1,0,-500,500,5,0,{}}));
  tflow->addWidget(number({"tune/release","Voltar a zero após (s, 0 = nunca)",0,-1,5,0,30,1,0,{}}));
  tv->addWidget(body);addFoldButton("tune",th,body);auto* tuneCard=card(content);tuneCard->setProperty("functionKey","tune");tuneCard->setProperty("panelKey","tune");v->addWidget(tuneCard);
 }
 v->addWidget(nrCard);
 auto* levelerContent=new QWidget;auto* lv=new QVBoxLayout(levelerContent);lv->setContentsMargins(0,0,0,0);auto* lh=new QHBoxLayout;
 auto* enabled=caption(new QCheckBox,"RX Leveler · after NR");bind("leveler/enabled",enabled,false);lh->addWidget(enabled);levelerGain_=new QLabel;levelerGain_->setWordWrap(true);lh->addWidget(levelerGain_,1);auto* reset=button("Defaults");reset->setObjectName("defaults/leveler");connect(reset,&QPushButton::clicked,this,[this]{loading_=true;for(const auto& key:defaults_.keys())if(key.startsWith("leveler/"))setValue(key,defaults_[key]);loading_=false;applyControls();});lh->addWidget(reset,0,Qt::AlignTop);lv->addLayout(lh);
 auto* lf=new QWidget;auto* lflow=new FlowLayout(lf,10);
 const QList<ParamDef> ldefs={{"leveler/target","Target (dBFS)",0,-1,-20,-40,-6,1,0,{}},{"leveler/boost","Maximum boost (dB)",0,-1,12,0,30,1,0,{}},{"leveler/gate","Boost threshold (dBFS)",0,-1,-52,-85,-20,1,0,{}},{"leveler/attack","Attack (ms)",0,-1,25,1,500,1,0,{}},{"leveler/release","Release (ms)",0,-1,400,20,5000,10,0,{}},{"leveler/hang","Hold / Hang (ms)",0,-1,0,0,3000,10,0,{}}};
 for(const auto& d:ldefs)lflow->addWidget(number(d));lv->addWidget(lf);addFoldButton("leveler",lh,lf);auto* levelerCard=card(levelerContent);levelerCard->setProperty("functionKey","leveler");levelerCard->setProperty("panelKey","leveler");v->addWidget(levelerCard);auto* gateContent=new QWidget;auto* gv=new QVBoxLayout(gateContent);gv->setContentsMargins(0,0,0,0);auto* gh=new QHBoxLayout;auto* gateEnable=caption(new QCheckBox,"Soft output gate");bind("gate/enabled",gateEnable,false);gh->addWidget(gateEnable);auto* gateStatus=new QLabel;gateStatus->setObjectName("gateStatus");gh->addWidget(gateStatus,1);auto* gateDefaults=button("Defaults");gateDefaults->setObjectName("defaults/gate");gh->addWidget(gateDefaults,0,Qt::AlignTop);connect(gateDefaults,&QPushButton::clicked,this,[this]{loading_=true;for(const auto& key:defaults_.keys())if(key.startsWith("gate/"))setValue(key,defaults_[key]);loading_=false;applyControls();});gv->addLayout(gh);
 auto* gateFields=new QWidget;gateFields->setObjectName("gateFields");auto* gf=new FlowLayout(gateFields,10);
 const QList<ParamDef> gdefs={{"gate/threshold","Gate threshold (dBFS)",0,-1,-50,-95,-10,1,0,{}},{"gate/hysteresis","Hysteresis (dB)",0,-1,4,.5,20,.5,1,{}},{"gate/hold","Gate hold (ms)",0,-1,180,0,3000,10,0,{}},{"gate/attack","Attack (ms)",0,-1,5,1,100,1,0,{}},{"gate/release","Release (ms)",0,-1,180,10,3000,10,0,{}},{"gate/depth","Gate attenuation (dB)",0,-1,18,0,60,1,0,{}}};for(const auto& d:gdefs)gf->addWidget(number(d));gv->addWidget(gateFields);auto* gateCard=card(gateContent);gateCard->setProperty("functionKey","leveler");gateCard->setProperty("panelKey","gate");addFoldButton("gate",gh,gateFields);v->addWidget(gateCard);v->addWidget(inputCard);
 status_=textLabel("Ready. Select a safe input and output route.");status_->setObjectName("statusMessage");v->addStretch(1);scroll->setWidget(body);layout->addWidget(scroll,1);layout->addWidget(status_); // always visible, never scrolled away
 // Visualization numeric settings also live in the profile registry.
 auto hiddenNumber=[&](const QString& key,double def,double min,double max,double step,int decimals){auto* n=new Numeric(this);n->setRange(min,max);n->setDecimals(decimals);n->setSingleStep(step);bind(key,n,def);n->hide();};
 auto* helpEnabled=new QCheckBox(this);bind("ui/tooltips",helpEnabled,true);helpEnabled->hide();
 // V2.7.15: new-version check and the panels shown in the main window.
 auto* updateCheck=new QCheckBox(this);bind("update/check",updateCheck,true);updateCheck->hide();
 for(const char* panel:{"notch","nb","tune","nr","leveler","gate","agc"}){auto* shown=new QCheckBox(this);bind(QString("ui/panel/")+panel,shown,true);shown->hide();}
 for(const char* tab:{"auto","nr","nr2","nr3","nr4","nr5","nr6"}){auto* shown=new QCheckBox(this);bind(QString("ui/nrtab/")+tab,shown,true);shown->hide();}
 connect(tabs_,&QTabBar::currentChanged,this,[this]{QTimer::singleShot(0,this,[this]{applyPanelVisibility();});}); // a hidden filter disappears once it is no longer in use
 auto* autoContrast=new QCheckBox(this);bind("appearance/autoContrast",autoContrast,true);autoContrast->hide();
 auto hiddenChoice=[&](const QString& key,const QStringList& labels,const QList<QVariant>& values,QVariant initial){auto* c=new QComboBox(this);for(int i=0;i<labels.size();i++)c->addItem(tx(labels[i]),values[i]);c->setProperty("sourceItems",labels);bind(key,c,initial);c->hide();};
 hiddenChoice("appearance/material",{"Cor do tema","Carbono cinzento","Preto","Alumínio escovado","Metálico","Granito negro","Mármore rosa","Imagem personalizada"},{0,1,2,3,4,5,6,7},0);auto* backgroundFile=new QLineEdit(this);bind("appearance/backgroundFile",backgroundFile,QString());backgroundFile->hide();
 hiddenChoice("recording/taps",{"Só entrada IN","Só saída OUT","IN e OUT: dois ficheiros","Estéreo: IN à esquerda / OUT à direita"},{1,2,3,4},3);hiddenChoice("recording/format",{"WAV PCM — sem perdas","FLAC — comprimido sem perdas","MP3 — tamanho reduzido"},{0,1,2},0);hiddenChoice("recording/bitrate",{"64 kbit/s — compacto","96 kbit/s — voz","128 kbit/s — normal","192 kbit/s — alta qualidade","320 kbit/s — máxima qualidade MP3"},{64,96,128,192,320},96);auto* sync=new QCheckBox(this);bind("recording/sync",sync,true);sync->hide();hiddenChoice("recording/timePreset",{"Sem limite","10 minutos","30 minutos","1 hora","2 horas","Personalizado"},{0,600,1800,3600,7200,-1},0);hiddenNumber("recording/maxMinutes",60,1,1440,1,0);hiddenNumber("recording/freePercent",10,0,50,1,0);hiddenNumber("recording/freeMB",1024,64,65536,64,0);
 hiddenChoice("recording/bits",{"16-bit","24-bit"},{16,24},16);hiddenChoice("recording/channels",{"Mono (L+R)/2","Estéreo"},{1,2},2);auto* folder=new QLineEdit(this);bind("recording/folder",folder,"Gravacoes");folder->hide();
 hiddenNumber("visual/waterSpeed",20,1,40,1,0);hiddenChoice("visual/palette",{"Personalizada","Clássica SDR","Térmica","Gelo","Escala de cinzentos"},{0,1,2,3,4},0);
 hiddenNumber("visual/smoothing",0.45,0,0.95,0.05,2);hiddenNumber("visual/floor",-100,-160,-20,5,0);hiddenNumber("visual/ceiling",0,-10,10,1,0);hiddenNumber("visual/height",190,135,500,5,0);hiddenNumber("visual/waterFloor",-100,-160,-20,5,0);hiddenNumber("visual/waterCeiling",-20,-80,0,5,0);
}

void MainWindow::refreshDevices(){
 const QString previousIn=value("audio/inputDevice").toString(),previousOut=value("audio/outputDevice").toString();
 QSignalBlocker bi(input_),bo(output_),bd(driver_);input_->clear();output_->clear();auto devices=audio_->devices();
 // V27: the driver is chosen first; each list then holds only that driver's devices.
 // The stored value stays "driver | device", so older sessions and profiles still match.
 QString driver=driver_->currentData().toString();if(driver.isEmpty())driver=previousIn.section(" | ",0,0);
 QStringList hosts;for(const auto& d:devices){const QString h=QString::fromStdString(d.host);if(!hosts.contains(h))hosts<<h;}
 std::stable_sort(hosts.begin(),hosts.end(),[](const QString& a,const QString& b){return a.contains("WASAPI")>b.contains("WASAPI");});
 driver_->clear();for(const auto& h:hosts)driver_->addItem(QString(h).remove("Windows "),h);
 int pick=driver_->findData(driver);if(pick<0)pick=driver_->findData(hosts.value(0));driver_->setCurrentIndex(pick);driver=driver_->currentData().toString();
 for(const auto& d:devices){if(QString::fromStdString(d.host)!=driver)continue;const QString name=QString::fromStdString(d.name),full=QString::fromStdString(d.host+" | "+d.name);if(d.inChannels){input_->addItem(name,d.index);input_->setItemData(input_->count()-1,full,Qt::UserRole+1);}if(d.outChannels){output_->addItem(name,d.index);output_->setItemData(output_->count()-1,full,Qt::UserRole+1);}}
 if(input_->findData(previousIn,Qt::UserRole+1)>=0)input_->setCurrentIndex(input_->findData(previousIn,Qt::UserRole+1));if(output_->findData(previousOut,Qt::UserRole+1)>=0)output_->setCurrentIndex(output_->findData(previousOut,Qt::UserRole+1));
}
QString MainWindow::modelPath()const {
 int choice=value("nr3/model").toInt();QDir dir(QCoreApplication::applicationDirPath());
 if(choice==2)return dir.filePath("models/rnnoise_weights_small.bin");if(choice==3)return dir.filePath("models/rnnoise_weights_large.bin");
 return choice==1?dir.filePath(value("nr3/file").toString()):QString();
}
void MainWindow::applyControls(){applyPanelVisibility();if(controls_.contains("nb/enabled"))audio_->setBlanker(value("nb/enabled").toBool(),value("nb/threshold").toDouble(),value("nb/width").toDouble());if(controls_.contains("tune/method")){audio_->setSsbTune(value("tune/enabled").toBool()?value("tune/method").toInt():0,value("tune/manual").toDouble(),value("tune/release").toDouble());controls_["tune/manual"]->setEnabled(value("tune/method").toInt()==1);controls_["tune/release"]->setEnabled(value("tune/method").toInt()==2);}if(controls_.contains("notch/auto")){audio_->setAutoNotch(value("notch/auto").toBool(),value("notch/taps").toInt(),value("notch/delay").toInt(),value("notch/gain").toDouble(),value("notch/leak").toDouble());int n=0;if(value("notch/manual").toBool())for(int i=1;i<=4;i++){const double f=value(QString("notch/f%1").arg(i)).toDouble();if(f>0)audio_->setManualNotch(n++,f,value(QString("notch/w%1").arg(i)).toDouble());}audio_->setManualNotchCount(n);if(auto* st=findChild<QLabel*>("notchStatus"))st->setText(tx("%1 manuais%2").arg(n).arg(value("notch/auto").toBool()?tx(" · automático ligado"):""));}if(tabs_&&controls_.contains("nr2/plus"))tabs_->setTabText(3,value("nr2/plus").toDouble()>0?"NR2+":"NR2");
 if(loading_||!gainIn_||!gainOut_||!tabs_||!controls_.contains("leveler/release"))return;
 if(value("visual/waterFloor").toDouble()>=value("visual/waterCeiling").toDouble())setValue("visual/waterCeiling",value("visual/waterFloor").toDouble()+1);
 for(auto* fold:findChildren<QToolButton*>())if(fold->property("foldBody").isValid()){auto* body=qobject_cast<QWidget*>(fold->property("foldBody").value<QObject*>());if(body)body->setVisible(!fold->isChecked());fold->setArrowType(fold->isChecked()?Qt::RightArrow:Qt::DownArrow);}

 if(value("audio/bandwidth").toDouble()>value("audio/rate").toDouble()*0.45){setValue("audio/bandwidth",6000);if(status_)status_->setText(tx("AF bandwidth adjusted to the sample rate."));}
 const int minimumQueue=2*value("audio/buffer").toInt();if(value("audio/prefill").toInt()<minimumQueue)setValue("audio/prefill",minimumQueue);
 audio_->setRecordingSync(value("recording/sync").toBool());audio_->setWasapiExclusive(value("audio/exclusive").toBool());
 audio_->setInputGainDb(value("audio/inputGain").toDouble());audio_->setOutputGainDb(value("audio/outputGain").toDouble());
 audio_->setMonoInput(value("audio/monoInput").toBool());audio_->setMonoOutput(value("audio/monoOutput").toBool());
 audio_->setRxLevelerEnabled(value("leveler/enabled").toBool());audio_->setRxLevelerTarget(value("leveler/target").toInt());audio_->setRxLevelerMaxBoost(value("leveler/boost").toInt());audio_->setRxLevelerGate(value("leveler/gate").toInt());audio_->setRxLevelerAttack(value("leveler/attack").toInt());audio_->setRxLevelerRelease(value("leveler/release").toInt());audio_->setRxLevelerHang(value("leveler/hang").toInt());
 OutputGateConfig gate;gate.enabled=value("gate/enabled").toBool();gate.threshold=value("gate/threshold").toDouble();gate.hysteresis=value("gate/hysteresis").toDouble();gate.holdMs=value("gate/hold").toDouble();gate.attackMs=value("gate/attack").toDouble();gate.releaseMs=value("gate/release").toDouble();gate.depthDb=value("gate/depth").toDouble();audio_->setOutputGate(gate);
 for(const auto& d:params_)if(d.supported&&d.id>=0&&d.mode!=6){double x=value(d.key).toDouble();if(d.id==2||d.id==43)x*=1e-6;if(d.id==3||d.id==44)x*=1e-3;audio_->setWdspParameter(d.id,x);}
 audio_->setNr6Model(value("nr6/model").toInt());for(const auto& d:params_)if(d.mode==6&&d.id>=0)audio_->setNr6Parameter(d.id,value(d.key).toDouble());audio_->setNr5Model(value("nr5/model").toInt());audio_->setNr3Mix(value("nr3/effect").toInt());audio_->setNr3InputGain(value("nr3/inputGain").toDouble());
 audio_->setNr4Mix(value("nr4/effect").toInt());audio_->setNr4Parameters(value("nr4/reduction").toDouble(),value("nr4/smoothing").toDouble(),value("nr4/whitening").toDouble(),value("nr4/rescale").toDouble(),value("nr4/algorithm").toInt());
 audio_->setNr3ModelPath(modelPath().toUtf8().toStdString());
 controls_["nr3/file"]->setVisible(value("nr3/model").toInt()==1);if(auto* choose=findChild<QPushButton*>("nr3/chooseModel"))choose->setVisible(value("nr3/model").toInt()==1);
 for(const auto& key:{"nr2/t1","nr2/t2"}){controls_[key]->setEnabled(value("nr2/gainMethod").toInt()==3);controls_[key]->setToolTip(tx("Applies to Trained gain method"));}
 for(const auto& key:{"nr2/level","nr2/factor","nr2/rate","nr2/taper"})controls_[key]->setEnabled(value("nr2/post").toBool());
 for(const auto& key:{"anf/taps","anf/delay","anf/gain","anf/leak"})controls_[key]->setEnabled(value("anf/enabled").toBool());
 const QDir dir(QCoreApplication::applicationDirPath());audio_->setWdspPath(dir.filePath("wdsp.dll").toUtf8().toStdString());audio_->setRnnoisePath(dir.filePath("rnnoise.dll").toUtf8().toStdString());audio_->setSpecbleachPath(dir.filePath("specbleach.dll").toUtf8().toStdString());
 AutoNrConfig ac;ac.enabled=value("auto/enabled").toBool();ac.weak=value("auto/weak").toInt();ac.strong=value("auto/strong").toInt();ac.method=value("auto/method").toInt();ac.margin=value("auto/margin").toDouble();ac.noiseMs=value("auto/noiseMs").toDouble();ac.smoothingMs=value("auto/smoothing").toDouble();ac.threshold=value("auto/threshold").toDouble();ac.hysteresis=value("auto/hysteresis").toDouble();ac.attackMs=value("auto/attack").toDouble();ac.releaseMs=value("auto/release").toDouble();ac.fadeMs=value("auto/fade").toDouble();ac.snr=value("auto/snr").toDouble();if(ac.enabled&&(ac.weak==ac.strong||(audio_->running()&&((ac.weak==3||ac.strong==3)&&!audio_->rn3Ready())))){ac.enabled=false;setValue("auto/enabled",false);status_->setText(tx("Select two different available filters for AUTO."));}
 if(!ac.enabled&&autoWasConfigured_){if(audio_->running()||audio_->stats().activeMode>0||autoPaused_){int heard=audio_->stats().activeMode;if(heard>=0&&heard<=6)mode_=heard;}autoPaused_=false;}
 if(ac.enabled&&!autoWasConfigured_)autoPaused_=false;autoWasConfigured_=ac.enabled;if(!ac.enabled)autoPaused_=false;audio_->setAutoNr(ac);audio_->setAutoSuspended(autoPaused_);controls_["auto/threshold"]->setEnabled(ac.method==0);controls_["auto/threshold"]->parentWidget()->setVisible(ac.method==0);controls_["auto/margin"]->parentWidget()->setVisible(ac.method==1);controls_["auto/snr"]->parentWidget()->setVisible(ac.method==2);if(autoMeter_)autoMeter_->setVisible(ac.method==2);for(const auto& k:{"auto/attack","auto/release","auto/smoothing"})controls_[k]->parentWidget()->setVisible(ac.method!=2);findChild<QPushButton*>("relearnNoise")->setEnabled(ac.method>=1);for(const auto& k:{"auto/margin","auto/noiseMs"})controls_[k]->setEnabled(ac.method>=1);
 AgcConfig gc;gc.enabled=value("agc/enabled").toBool();gc.position=value("agc/position").toInt();gc.target=value("agc/target").toDouble();gc.maxBoost=value("agc/boost").toDouble();gc.threshold=value("agc/threshold").toDouble();gc.attack=value("agc/attack").toDouble();gc.release=value("agc/release").toDouble();if(gc.enabled&&audio_->running()&&!audio_->agcReady()){gc.enabled=false;setValue("agc/enabled",false);status_->setText(tx("AGC unavailable"));}gc.strategy=value("agc/strategy").toInt();gc.top=value("agc/top").toDouble();gc.slope=value("agc/slope").toDouble();gc.hang=value("agc/hang").toDouble();gc.hangThreshold=value("agc/hangThreshold").toDouble();gc.fixed=value("agc/fixed").toDouble();audio_->setInputAgc(gc);controls_["agc/top"]->setEnabled(gc.strategy!=0&&gc.strategy!=6);controls_["agc/fixed"]->setEnabled(gc.strategy==6);controls_["agc/hang"]->setEnabled(gc.strategy==0||gc.strategy==7);findChild<QLabel*>("agcTopValue")->setText(QString::number(int(gc.top))+" dB");for(const auto& key:{"agc/boost","agc/threshold","agc/attack","agc/release"})controls_[key]->setEnabled(gc.strategy==0||((key==QString("agc/attack")||key==QString("agc/release"))&&gc.strategy==7));audio_->setBandwidth(value("audio/bandwidth").toDouble());
 audio_->setMode(static_cast<DspBackend::Mode>(mode_));

 const int monitorLayout=value("visual/layout").toInt(),visualMode=value("visual/mode").toInt();
 inputVisualBox_->setVisible(monitorLayout==1||monitorLayout==2);outputVisualBox_->setVisible(monitorLayout==0||monitorLayout==1);visualPair_->setVisible(monitorLayout!=3);
 chain_->setVisible(value("visual/showChain").toBool());
 // Detailed visualization controls live only in Settings.
 scope_->setVisualHeight(value("visual/height").toInt());scopeIn_->setVisualHeight(value("visual/height").toInt());scope_->syncControls();scopeIn_->syncControls();refreshHelp();

}
void MainWindow::selectMode(int m){
 const bool autoPage=m==7;
 // An explicit NR selection after OFF is a manual command. Clear suspension
 // BEFORE applyControls can restore the previously audible AUTO mode.
 if(!loading_&&m>=1&&m<=6&&autoPaused_){loading_=true;setValue("auto/enabled",false);loading_=false;autoWasConfigured_=false;autoPaused_=false;}


 const bool automatic=value("auto/enabled").toBool();
 if(!autoPage&&!automatic&&audio_->running()&&((m==3&&!audio_->rn3Ready())||(m==4&&!audio_->nr4Ready())||((m==1||m==2||m==5||m==6)&&!audio_->wdspReady()))){QSignalBlocker block(tabs_);tabs_->setCurrentIndex(mode_?mode_+1:0);status_->setText(tx("Requested DSP is unavailable; current filter was kept."));return;}
 if(!loading_&&!autoPage&&!automatic){autoWasConfigured_=false;autoPaused_=false;}
 if(!loading_&&automatic&&m==0)autoPaused_=true;
 if(!autoPage&&(!automatic||m==0))mode_=std::clamp(m,0,6);
 const int tab=autoPage?1:(m>0?m+1:0),page=autoPage?7:std::clamp(m,0,6);
 if(tabs_->currentIndex()!=tab){QSignalBlocker b(tabs_);tabs_->setCurrentIndex(tab);}parameters_->setCurrentIndex(page);parameters_->updateGeometry();QTimer::singleShot(0,this,[this]{auto* p=parameters_->currentWidget();p->layout()->activate();int h=p->layout()->totalHeightForWidth(parameters_->width());if(h<0)h=p->sizeHint().height();parameters_->setFixedHeight(std::max(60,h+4));});
 for(int i=0;i<parameters_->count();i++)parameters_->widget(i)->setSizePolicy(QSizePolicy::Expanding,i==page?QSizePolicy::Preferred:QSizePolicy::Ignored);
 if(!loading_)applyControls();updateFunctionFrames();
}
void MainWindow::clickNrTab(int tab,bool wasSelected){
 if(tab==1){bool turnOff=value("auto/enabled").toBool()&&!autoPaused_&&wasSelected;setValue("auto/enabled",!turnOff);if(!turnOff)autoPaused_=false;selectMode(7);}
 else selectMode(tab>1?tab-1:0);
}
void MainWindow::resetNrPage(){int page=parameters_->currentIndex();if(page!=7){defaultsFor(page);return;}loading_=true;for(const auto& key:defaults_.keys())if(key.startsWith("auto/")&&key!="auto/enabled")setValue(key,defaults_[key]);loading_=false;applyControls();}
void MainWindow::defaultsFor(int mode){loading_=true;for(const auto& d:params_)if(d.mode==mode)setValue(d.key,d.value);if(mode==3){setValue("nr3/model",0);setValue("nr3/file",QString());}loading_=false;applyControls();}
void MainWindow::routeLock(bool running){
 for(const auto& key:{"audio/driver","audio/inputDevice","audio/outputDevice","audio/rate","audio/buffer","audio/prefill","audio/exclusive"})if(controls_.contains(key))controls_[key]->setEnabled(!running);
 if(auto* choose=findChild<QPushButton*>("nr3/chooseModel"))choose->setEnabled(true);
 if(auto* restore=findChild<QPushButton*>("defaults/3"))restore->setEnabled(true);
 if(auto* reset=findChild<QPushButton*>("defaults/input"))reset->setEnabled(true);
 if(auto* reset=findChild<QPushButton*>("defaults/5"))reset->setEnabled(true);
 controls_["nr5/model"]->setEnabled(true);
 start_->setProperty("sourceText",running?"Stop audio":"Start audio");start_->setText(tx(running?"Stop audio":"Start audio"));routesToggle_->setChecked(!running);
}
// Windows hides recording devices, virtual cables included, when desktop apps are not
// allowed to use the microphone.
static bool microphoneBlocked(){
#ifdef Q_OS_WIN
 const QString path="Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone";
 for(const QString& key:{QString("HKEY_CURRENT_USER\\"+path),QString("HKEY_CURRENT_USER\\"+path+"\\NonPackaged"),QString("HKEY_LOCAL_MACHINE\\"+path)}){QSettings s(key,QSettings::NativeFormat);if(s.value("Value").toString().compare("Deny",Qt::CaseInsensitive)==0)return true;}
#endif
 return false;
}
void MainWindow::startProblem(const QString& text){
 const bool microphone=microphoneBlocked();
 const QString message=microphone?tx("O Windows está a bloquear o microfone para as aplicações de ambiente de trabalho. Essa permissão também vale para cabos virtuais e entradas de linha.\n\nAtiva em Definições → Privacidade e segurança → Microfone → \"Permitir que as aplicações de ambiente de trabalho acedam ao microfone\".\n\nDetalhe: ")+text:text;
 status_->setText(message.simplified());
 if(!isVisible())return;
 auto* box=new QMessageBox(QMessageBox::Warning,"Ham DSP Studio",tx("O áudio não arrancou.")+"\n\n"+message,QMessageBox::Ok,this);box->setObjectName("startProblem");box->setAttribute(Qt::WA_DeleteOnClose);
 if(microphone){auto* open=box->addButton(tx("Abrir definições"),QMessageBox::ActionRole);connect(open,&QAbstractButton::clicked,this,[]{QDesktopServices::openUrl(QUrl("ms-settings:privacy-microphone"));});}
 box->open(); // not modal to the event loop: the program keeps responding
}
void MainWindow::startStop(){
 if(audio_->running()){audio_->stop();routeLock(false);return;}
 if(input_->currentIndex()<0||output_->currentIndex()<0){startProblem(tx("Audio device unavailable"));return;}
 if((mode_==3|| (value("auto/enabled").toBool()&&(value("auto/weak").toInt()==3||value("auto/strong").toInt()==3)))&&value("audio/rate").toInt()!=48000){startProblem(tx("RNNoise requires 48000 Hz"));return;}
 if(mode_==3&&value("nr3/model").toInt()!=0&&!QFileInfo::exists(modelPath())){startProblem(tx("External model file not found"));return;}
 applyControls();
 if(!audio_->start(input_->currentData().toInt(),output_->currentData().toInt(),value("audio/rate").toInt(),value("audio/buffer").toUInt(),value("audio/prefill").toUInt())){const QString problem=QString::fromStdString(audio_->lastError());routeLock(false);startProblem(problem);return;}
 routeLock(true);status_->setText(tx("Audio running. Latency is estimated, not measured by loopback."));
 if(const int refused=audio_->exclusiveRefused()){const QString where=refused==3?tx("entrada e saída"):refused==1?tx("entrada"):tx("saída");const QString notice=tx("O dispositivo ou o Windows recusou o WASAPI exclusivo na %1 (%2). O áudio arrancou em modo partilhado. Ver nas propriedades do dispositivo, separador Avançadas: \"Permitir que as aplicações assumam o controlo exclusivo\".").arg(where,QString::fromStdString(audio_->exclusiveReason()));status_->setText(notice);if(isVisible()){auto* box=new QMessageBox(QMessageBox::Information,"Ham DSP Studio",notice,QMessageBox::Ok,this);box->setObjectName("exclusiveRefused");box->setAttribute(Qt::WA_DeleteOnClose);box->open();}}
 if(recordArmed_)toggleRecording();
}
void MainWindow::updateAudio(){
 const bool running=audio_->running();const auto s=audio_->stats();updateRecording();
 if(auto* modelStatus=findChild<QLabel*>("nr3/modelStatus"))modelStatus->setText(QString::fromStdString(audio_->nr3ModelStatus()).isEmpty()?tx("NR3: clássico, pequeno/grande modernos e ficheiro externo disponíveis. Troca durante o áudio a 48 kHz."):QString::fromStdString(audio_->nr3ModelStatus()));
 const uint64_t recovered=s.recoveredInputFrames+s.recoveredOutputFrames;
 if(running&&recovered>lastRecoverySeen_)status_->setText(tx("Recuperação de atraso: foram descartadas amostras antigas. Se repetir com NR5 Premium, experimentar Voice Standard ou entrada mono."));
 lastRecoverySeen_=recovered;
 tabs_->setActual((running?s.activeMode:(value("auto/enabled").toBool()?0:mode_))>0?(running?s.activeMode:mode_)+1:0);tabs_->setAutoState(value("auto/enabled").toBool()&&!autoPaused_);
 ChainState chain;chain.stats=s;chain.running=running;chain.monoInput=value("audio/monoInput").toBool();chain.monoOutput=value("audio/monoOutput").toBool();chain.leveler=value("leveler/enabled").toBool();chain.inputGain=value("audio/inputGain").toDouble();chain.outputGain=value("audio/outputGain").toDouble();chain.weak=value("auto/weak").toInt();chain.strong=value("auto/strong").toInt();chain_->setState(chain);
 state_->setText(running?tx("Running")+" · "+DspBackend::name(audio_->activeMode()):tx("Stopped"));
 const double meterMs=double(meterClock_.restart());
 // VU tap A reads the actual pre-trim monitor, just like its spectrum.
 // Tap B is the actual output. Channel selection applies to both VUs too.
 auto displayPeak=[](const std::vector<float>& samples){double peak=0;for(float f:samples)peak=std::max(peak,std::abs(double(f)));return peak;};
 const int meterChannel=value("visual/channel").toInt();
 inMeter_.update(running?displayPeak(audio_->inputVisualSamples(256,meterChannel)):0,s.inputOverSamples,meterMs,running);outMeter_.update(running?displayPeak(audio_->outputVisualSamples(256,meterChannel)):0,s.outputClipSamples,meterMs,running);
 scopeIn_->setMeter(inMeter_.barDb,inMeter_.clipped,inMeter_.numberDb);scope_->setMeter(outMeter_.barDb,outMeter_.clipped,outMeter_.numberDb);
 detectorDisplayMs_+=meterMs;if(detectorDisplayMs_>=250){detectorDisplay_=std::round(s.detectorDbfs);levelerDisplay_=std::round(s.levelerInputDbfs);detectorDisplayMs_=0;}
 inputAgcGain_->setText(QString("AGC: %1 dB · Input ≥ 0 dBFS: %2 · Output clipping: %3").arg(s.inputAgcGainDb,0,'f',1).arg(s.inputOverSamples).arg(s.outputClipSamples)+tx(" · Recuperação: %1 ms · Máximo: %2 dB").arg(s.agcEffectiveReleaseMs,0,'f',0).arg(s.agcEffectiveMaxDb,0,'f',0));
 autoState_->setText(value("auto/enabled").toBool()?QString("AUTO · %1 · %2 → %3 · %4 dBFS RMS · Noise %5 dBFS · ↑%6 / ↓%7 dBFS%8").arg(tx(value("auto/method").toInt()?"Adaptive":"Fixed threshold")).arg(DspBackend::name(static_cast<DspBackend::Mode>(value("auto/weak").toInt()))).arg(DspBackend::name(static_cast<DspBackend::Mode>(value("auto/strong").toInt()))).arg(detectorDisplay_,0,'f',0).arg(s.noiseDbfs,0,'f',0).arg(s.autoThresholdDbfs,0,'f',0).arg(s.autoLowerDbfs,0,'f',0).arg(autoPaused_?" · BYPASS":""):tx("Manual"));
 if(value("auto/enabled").toBool()&&value("auto/method").toInt()==2)autoState_->setText(tx("AUTO · sinal/ruído %1 dB · %2 → %3 acima de %4 dB · agora %5%6").arg(std::max(0.,s.signalDbfs-s.noiseDbfs),0,'f',0).arg(DspBackend::name(static_cast<DspBackend::Mode>(value("auto/weak").toInt()))).arg(DspBackend::name(static_cast<DspBackend::Mode>(value("auto/strong").toInt()))).arg(value("auto/snr").toDouble(),0,'f',0).arg(s.autoStrong?"forte":"fraco").arg(autoPaused_?" · BYPASS":""));
 if(value("auto/enabled").toBool()&&value("auto/method").toInt()==1){autoState_->setText(autoState_->text()+" · "+tx(s.noiseAcquisition<2?"Acquiring reference - use a noise-only pause":"Estimated reference - Relearn during a pause if needed"));if(s.noiseDbfs+value("auto/margin").toDouble()>-3)autoState_->setText(autoState_->text()+" · "+tx("Margin too high for the current noise floor"));}
 findChild<QLabel*>("gateStatus")->setText(value("gate/enabled").toBool()?QString("%1 dB · ").arg(s.gateGainDb,0,'f',1)+tx(s.gateOpen?"Open":"Attenuating"):tx("Off"));
 levelerGain_->setText(tx("Actual gain")+QString(": %1 dB · ").arg(s.levelerGainDb,0,'f',1)+tx("Leveler input RMS")+QString(": %1 dBFS").arg(levelerDisplay_,0,'f',0));
 if(!running){latencyDisplay_=0;latencyDisplayMs_=0;}else if(latencyDisplay_<=0)latencyDisplay_=s.estimateLatencyMs;else latencyDisplay_+=(1-std::exp(-std::clamp(meterMs,0.0,1000.0)/1000.0))*(s.estimateLatencyMs-latencyDisplay_);
 if(running){dspSum_+=s.dspCpuPercent;dspCount_++;dspMs_+=meterMs;if(dspMs_>=1000){dspHistory_.push_back(dspSum_/std::max(1,dspCount_));dspFilter_.push_back(tabs_->tabText(tabs_->currentIndex()));if(dspHistory_.size()>300){dspHistory_.removeFirst();dspFilter_.removeFirst();}dspSum_=dspMs_=0;dspCount_=0;}}
 if(auto* meter=static_cast<AutoLevelMeter*>(autoMeter_)){const bool on=running&&value("auto/enabled").toBool()&&value("auto/method").toInt()==2;const double snr=value("auto/snr").toDouble(),hyst=std::clamp(value("auto/hysteresis").toDouble(),.5,snr*.5);meter->setVisible(value("auto/method").toInt()==2);auto key=[](int m){return m==1?QString("nr"):"nr"+QString::number(m);};meter->colors(QColor(colors_.value(key(value("auto/weak").toInt()),"#ff7900")),QColor(colors_.value(key(value("auto/strong").toInt()),"#35c875")));meter->set(s.noiseDbfs,s.signalDbfs,s.noiseDbfs+snr,s.noiseDbfs+snr-hyst,s.autoStrong,on);}
 if(auto* ns=findChild<QLabel*>("nbStatus")){const auto& nb=audio_->blanker();QStringList found;for(int i=0;i<ImpulseBlanker::kSources;i++)if(nb.sourceHz(i)>0)found<<tx("%1 Hz (corte %2 ms)").arg(nb.sourceHz(i),0,'f',nb.sourceHz(i)<10?2:1).arg(nb.sourceWidthMs(i),0,'f',1);
  const QString band=!nb.bandMeasured()?tx("banda: a medir"):tx("banda %1–%2 kHz").arg(nb.bandLowHz()/1000,0,'f',1).arg(nb.bandHighHz()/1000,0,'f',1)+" · "+tx("%1 estalidos/s").arg(nb.clicksPerSecond());
  ns->setText(!value("nb/enabled").toBool()?tx("desligado"):(found.isEmpty()?tx("à procura de ritmos"):tx("a cortar: ")+found.join(" · "))+" · "+band);
  if(nb.changes()!=nbSeen_){nbSeen_=nb.changes();QString was=nbFound_.join(" · "),now=found.join(" · ");
   for(const auto& f:found)if(!nbFound_.contains(f.section(" (",0,0)))nbLog_.prepend(QTime::currentTime().toString("HH:mm:ss")+"  "+tx("nova fonte:")+" "+f);
   for(const auto& f:nbFound_)if(std::none_of(found.begin(),found.end(),[&](const QString& g){return g.startsWith(f);}))nbLog_.prepend(QTime::currentTime().toString("HH:mm:ss")+"  "+tx("fonte terminou:")+" "+f+" Hz");
   while(nbLog_.size()>5)nbLog_.removeLast();nbFound_.clear();for(const auto& f:found)nbFound_<<f.section(" (",0,0);
   if(auto* lg=findChild<QLabel*>("nbLog"))lg->setText(nbLog_.join("\n"));if(!nbLog_.isEmpty())status_->setText("NB: "+nbLog_.first().section("  ",1));}}
 if(auto* ts=findChild<QLabel*>("tuneStatus")){const int tm=value("tune/enabled").toBool()?value("tune/method").toInt():0;ts->setText(tm==0?tx("desligada"):tm==1?tx("manual: %1 Hz").arg(value("tune/manual").toDouble(),0,'f',0):!running?tx("automática: à espera de áudio"):audio_->ssbTuneConfidence()>=3.0?tx("automática: desvio %1 Hz · a corrigir %2 Hz").arg(audio_->ssbTuneEstimate(),0,'f',0).arg(audio_->ssbTuneApplied(),0,'f',0):tx("automática: à procura de voz (correção atual %1 Hz)").arg(audio_->ssbTuneApplied(),0,'f',0));}
 latencyDisplayMs_+=meterMs;if(latencyDisplayMs_>=250||!running){metrics_->setText(tx("Estimated latency")+QString(": %1 ms").arg(latencyDisplay_,0,'f',0)+(running?QString(" · DSP %1%").arg(s.dspCpuPercent,0,'f',0):QString()));latencyDisplayMs_=0;}
 metrics_->setProperty("settingsSection","diagnostics");metrics_->setStyleSheet(running&&s.estimateLatencyMs>value("ui/latencyWarning").toDouble()?"QLabel{background:#b22b32;color:white;border-radius:4px;padding:5px;}":"QLabel{border:1px solid #666;border-radius:4px;padding:5px;}");
 metrics_->setToolTip(tx("Driver + queues + declared DSP delay. No round-trip measurement.")+QString("\nI/O drivers: %1 / %2 ms; DSP: %3 ms; FFT: %4 ms").arg(s.driverInputMs).arg(s.driverOutputMs).arg(s.algorithmMs).arg(scope_->computeMs(),0,'f',2)+(running&&s.clockActive?tx("\nRelógios entrada/saída: %1").arg(s.clockLocked?tx("correção %1 ppm").arg(s.clockPpm,0,'f',0):tx("a medir…")):QString()));
 VisualConfig c;c.mode=value("visual/mode").toInt();c.fft=value("visual/fft").toInt();c.window=value("visual/window").toInt();c.zoom=(c.mode==0||c.mode==4)?value("visual/amplitudeZoom").toInt():1;c.smoothing=value("visual/smoothing").toDouble();c.floor=value("visual/floor").toDouble();c.ceiling=value("visual/ceiling").toDouble();c.peakHold=value("visual/peakOutput").toBool();c.maxHz=value("visual/range").toDouble();
 c.waterSpeed=value("visual/waterSpeed").toDouble();c.palette=value("visual/palette").toInt();if(value("notch/manual").toBool())for(int i=1;i<=4;i++){const double f=value(QString("notch/f%1").arg(i)).toDouble();if(f>0)c.notches.push_back(f);}c.barAuto=value("visual/barAuto").toBool();c.barStyle=value("visual/barStyle").toInt();c.barGradient=value("visual/barGradient").toBool();c.waterAuto=value("visual/waterAuto").toBool();c.waterFloor=value("visual/waterFloor").toDouble();c.waterCeiling=value("visual/waterCeiling").toDouble();
 int channel=value("visual/channel").toInt();c.signalId=channel;scope_->setData(running?audio_->outputVisualSamples(8192,channel):std::vector<float>(8192,0),running?audio_->sampleRate():value("audio/rate").toInt(),c);
 c.peakHold=value("visual/peakInput").toBool();if(inputVisualBox_->isVisible())scopeIn_->setData(running?audio_->inputVisualSamples(8192,channel):std::vector<float>(8192,0),running?audio_->sampleRate():value("audio/rate").toInt(),c);
 if(running&&!audio_->streamsHealthy()){audio_->stop();routeLock(false);status_->setText(tx("Audio device unavailable"));}
}
QJsonObject MainWindow::controlsJson()const{QJsonObject object;for(auto it=controls_.begin();it!=controls_.end();++it)object[it.key()]=QJsonValue::fromVariant(value(it.key()));return object;}
QJsonObject MainWindow::profile()const{
 QJsonObject object;object["application"]="Ham DSP Studio";object["schemaVersion"]=1;object["version"]="27";object["settings"]=controlsJson();object["filterMode"]=mode_;object["parameterPage"]=parameters_->currentIndex();object["autoSuspended"]=autoPaused_;object["language"]=language_;object["currentProfile"]=currentProfile_;
 QJsonObject colors;for(auto i=colors_.begin();i!=colors_.end();++i)colors[i.key()]=i.value();object["colors"]=colors;
 object["geometry"]=QJsonObject{{"x",x()},{"y",y()},{"width",width()},{"height",height()}};return object;
}
bool MainWindow::applyProfile(const QJsonObject& object,QString* error){
 auto fail=[&](QString message){if(error)*error=message;return false;};
 if(audio_->running())return fail(tx("Stop audio before loading a profile."));
 if((object.value("application").toString()!="Ham DSP Studio"&&object.value("application").toString()!="NR DSP Studio")||object.value("schemaVersion").toInt()!=1||!object.value("settings").isObject())return fail(tx("Invalid profile"));
 QJsonObject settings=object.value("settings").toObject();
 if(!settings.contains("visual/amplitudeZoom")&&settings.contains("visual/zoom"))settings["visual/amplitudeZoom"]=settings.value("visual/zoom");settings.remove("visual/zoom");
 if(settings.contains("visual/peakHold")){if(!settings.contains("visual/peakInput"))settings["visual/peakInput"]=settings["visual/peakHold"];if(!settings.contains("visual/peakOutput"))settings["visual/peakOutput"]=settings["visual/peakHold"];settings.remove("visual/peakHold");}
 bool migratedFloor=false;
 if(object.value("version").toString().toInt()<14&&settings.value("nr5/floor").isDouble()){
  double floor=settings.value("nr5/floor").toDouble();if(std::isfinite(floor)&&floor>=-80&&floor< -60){settings["nr5/floor"]=-60;migratedFloor=true;}
 }
 if(settings.value("auto/enabled").toBool()&&settings.value("auto/weak").toInt(5)==settings.value("auto/strong").toInt(2))return fail(tx("Invalid profile")+": AUTO NR requires different filters");
 if(settings.value("audio/bandwidth").toDouble(10000)>settings.value("audio/rate").toDouble(48000)*0.45)return fail(tx("Invalid profile")+": AF bandwidth / sample rate");
 for(auto i=settings.begin();i!=settings.end();++i){auto* control=controls_.value(i.key());if(!control)continue;
   if(auto* n=qobject_cast<QDoubleSpinBox*>(control)){if(!i.value().isDouble()||!std::isfinite(i.value().toDouble())||i.value().toDouble()<n->minimum()||i.value().toDouble()>n->maximum())return fail(tx("Invalid profile")+": "+i.key());}
   else if(auto* c=qobject_cast<QComboBox*>(control)){if(c==driver_){if(!i.value().isString()&&!i.value().isNull())return fail(tx("Invalid profile"));}else if(c->property("device").toBool()){if(!i.value().isString())return fail(tx("Invalid profile"));}else if(c->findData(i.value().toVariant())<0)return fail(tx("Invalid profile")+": "+i.key());}
   else if(qobject_cast<QAbstractButton*>(control)){if(!i.value().isBool())return fail(tx("Invalid profile")+": "+i.key());}
   else if(auto* s=qobject_cast<QSlider*>(control)){if(!i.value().isDouble()||i.value().toInt()<s->minimum()||i.value().toInt()>s->maximum()||i.value().toDouble()!=i.value().toInt())return fail(tx("Invalid profile"));}
   else if(qobject_cast<QLineEdit*>(control)){if(!i.value().isString())return fail(tx("Invalid profile"));}
 }
 QString recordingFolder=settings.value("recording/folder").toString("Gravacoes").replace('\\','/');if(recordingFolder.trimmed().isEmpty()||QDir::isAbsolutePath(recordingFolder)||recordingFolder.split('/').contains(".."))return fail(tx("Invalid profile")+": recording/folder");
 QString bg=settings.value("appearance/backgroundFile").toString();if(QDir::isAbsolutePath(bg)||bg.split('/').contains("..")||bg.contains('\\'))return fail(tx("Invalid profile")+": appearance/backgroundFile");
 QString model=settings.value("nr3/file").toString();if(QDir::isAbsolutePath(model)||model.split('/').contains("..")||model.contains('\\'))return fail(tx("Invalid profile")+": nr3/file");
 int filter=object.value("filterMode").toInt(-1);if(filter<0||filter>6)return fail(tx("Invalid profile"));
 QString lang=object.value("language").toString("pt_PT");if(!languages().contains(lang))return fail(tx("Invalid profile"));
 QJsonObject colors=object.value("colors").toObject();for(auto i=colors.begin();i!=colors.end();++i)if(!QColor(i.value().toString()).isValid())return fail(tx("Invalid profile"));
 if(settings.value("visual/floor").toDouble(-100)>=settings.value("visual/ceiling").toDouble(0))return fail(tx("Invalid profile"));
 if(settings.value("visual/waterFloor").toDouble(-100)>=settings.value("visual/waterCeiling").toDouble(-20))return fail(tx("Invalid profile")+": waterfall range");
 loading_=true;QStringList missing;
 for(auto i=defaults_.begin();i!=defaults_.end();++i)setValue(i.key(),settings.contains(i.key())?settings.value(i.key()).toVariant():i.value());
 for(const auto& key:{"audio/inputDevice","audio/outputDevice"})if(settings.contains(key)&&!settings.value(key).toString().isEmpty()&&value(key).toString()!=settings.value(key).toString())missing<<settings.value(key).toString();
 restoreTheme();for(auto i=colors.begin();i!=colors.end();++i)if(colors_.contains(i.key()))colors_[i.key()]=i.value().toString();if(!colors.contains("active"))colors_["active"]=colors_["accent"];
 if(!missing.isEmpty()){setValue("audio/inputGain",0);setValue("audio/outputGain",-12);}
 autoPaused_=object.value("autoSuspended").toBool(false);autoWasConfigured_=value("auto/enabled").toBool();currentProfile_=QFileInfo(object.value("currentProfile").toString()).fileName();mode_=filter;selectMode(filter);int page=object.value("parameterPage").toInt(filter);if(object.value("version").toString().toInt()<24&&page==6)page=7;if(page>=0&&page<=7)selectMode(page);mode_=filter;loading_=false;applyControls();setLanguage(lang);applyTheme();restoreGeometrySafe(object.value("geometry").toObject());
 if(migratedFloor)status_->setText(tx("Legacy profile: Mask Floor adjusted to the RX1 minimum of -60 dB."));
 if(!missing.isEmpty())status_->setText(tx("Missing device: a safe alternative was selected. Audio remains stopped."));
 return true;
}
void MainWindow::restoreGeometrySafe(const QJsonObject& g){
 QRect desired(g.value("x").toInt(-100000),g.value("y").toInt(-100000),g.value("width").toInt(width()),g.value("height").toInt(height()));
 QScreen* selected=QGuiApplication::screenAt(QCursor::pos());if(!selected)selected=QGuiApplication::primaryScreen();qint64 best=0;
 for(auto* screen:QGuiApplication::screens()){QRect hit=screen->availableGeometry().intersected(desired);qint64 area=qint64(hit.width())*hit.height();if(area>best){best=area;selected=screen;}}
 QRect available=selected->availableGeometry().adjusted(8,40,-8,-8);int w=std::clamp(desired.width(),std::min(600,available.width()),available.width());int h=std::clamp(desired.height(),std::min(360,available.height()),available.height());
 int px=best?desired.x():available.center().x()-w/2,py=best?desired.y():available.top()+16;
 setGeometry(std::clamp(px,available.left(),available.right()-w+1),std::clamp(py,available.top(),available.bottom()-h+1),w,h);
}
void MainWindow::showEvent(QShowEvent* e){QMainWindow::showEvent(e);QTimer::singleShot(0,this,[this]{
 QScreen* sc=screen();if(!sc)sc=QGuiApplication::primaryScreen();QRect a=sc->availableGeometry().adjusted(8,24,-8,-8),f=frameGeometry();
 if(f.width()>a.width()||f.height()>a.height())resize(std::max(600,a.width()-(f.width()-width())),std::max(360,a.height()-(f.height()-height())));
 f=frameGeometry();move(std::clamp(f.x(),a.left(),std::max(a.left(),a.right()-f.width()+1)),std::clamp(f.y(),a.top(),std::max(a.top(),a.bottom()-f.height()+1)));
 });}
void MainWindow::saveSession(){QSaveFile file(configDir_+"/session.json");bool saved=false;if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(profile()).toJson(QJsonDocument::Indented));saved=file.commit();}if(!saved&&status_)status_->setText(tx("Não foi possível guardar as definições em ")+QDir::toNativeSeparators(configDir_));}
void MainWindow::loadSession(){QFile file(configDir_+"/session.json");if(file.open(QIODevice::ReadOnly)){QString error;auto document=QJsonDocument::fromJson(file.readAll());if(document.isObject()&&applyProfile(document.object(),&error))return;status_->setText(tx("Invalid profile")+": "+error);}restoreGeometrySafe({});}
QString MainWindow::profileDir()const{QString dir=userDir_.isEmpty()?QCoreApplication::applicationDirPath()+"/Presets":userDir_+"/Perfis";QDir().mkpath(dir);return dir;}
void MainWindow::saveProfile(bool saveAs){
 QString name=currentProfile_;if(saveAs||name.isEmpty()){bool ok=false;name=QInputDialog::getText(this,tx("Save profile as"),tx("Profile name"),QLineEdit::Normal,name,&ok);if(!ok||name.trimmed().isEmpty())return;}
 name=QFileInfo(name).fileName();if(name=="."||name=="..")return;if(!name.endsWith(".json"))name+=".json";
 QSaveFile file(profileDir()+"/"+name);if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(profile()).toJson(QJsonDocument::Indented));if(file.commit()){currentProfile_=name;savedProfileState_=settingsFingerprint();status_->setText(tx("Profile saved"));}}
}
void MainWindow::loadProfileFile(const QString& path){QFile file(path);if(!file.open(QIODevice::ReadOnly))return;QString error;if(!applyProfile(QJsonDocument::fromJson(file.readAll()).object(),&error))QMessageBox::warning(this,tx("Profile"),error);else{currentProfile_=QFileInfo(path).fileName();savedProfileState_=settingsFingerprint();status_->setText(tx("Profile loaded"));}}

void MainWindow::addFoldButton(const QString& id,QBoxLayout* header,QWidget* body){
 auto* fold=new QToolButton;fold->setCheckable(true);fold->setProperty("foldBody",QVariant::fromValue<QObject*>(body));fold->setProperty("sourceTooltip","Show or hide settings without changing processing");fold->setToolTip(tx("Show or hide settings without changing processing"));fold->setArrowType(Qt::DownArrow);fold->setAccessibleName(tx("Show or hide settings without changing processing"));bind("ui/collapsed/"+id,fold,false);header->addWidget(fold,0,Qt::AlignTop);
}
void MainWindow::updateFunctionFrames(){
 for(auto* frame:findChildren<QFrame*>())if(frame->property("functionKey").isValid()){
  QString key=frame->property("functionKey").toString();if(frame->property("nrPanel").toBool()&&parameters_){int page=parameters_->currentIndex();key=page==7?"auto":page==0?"border":page==1?"nr":"nr"+QString::number(page);}
  frame->setProperty("renderedFunctionKey",key);frame->setStyleSheet("QFrame#card{background:"+colors_["panel"]+";border:2px solid "+colors_.value(key,colors_["border"])+";border-radius:9px;}");
 }
}
void MainWindow::restoreTheme(){colors_={{"nr6","#ff5533"},{"notch","#f080c0"},{"tune","#5ad1c8"},{"nb","#e0c040"},{"nr","#ff7900"},{"nr2","#35c875"},{"nr3","#3c9cfa"},{"nr4","#c478ee"},{"nr5","#ffb43c"},{"auto","#00c5c8"},{"agc","#e6c94e"},{"leveler","#5ad2a2"},{"inputGain","#f28254"},{"outputGain","#71aff0"},{"base","#0b0b0d"},{"panel","#1a1a1e"},{"accent","#ff7900"},{"text","#f4f0e9"},{"active","#ff7900"},{"buttonText","#111111"},{"border","#44444d"},{"signal","#ff7900"},{"spectrum","#ffb35c"},{"waterLow","#07172e"},{"waterHigh","#ffdf48"}};}
void MainWindow::applyTheme(){
 auto luminance=[](const QColor& c){auto linear=[](double x){return x<=0.04045?x/12.92:std::pow((x+0.055)/1.055,2.4);};return 0.2126*linear(c.redF())+0.7152*linear(c.greenF())+0.0722*linear(c.blueF());};
 auto ratio=[&](const QColor& a,const QColor& b){double x=luminance(a),y=luminance(b);return (std::max(x,y)+0.05)/(std::min(x,y)+0.05);};
 auto contrast=[&](const QString& foreground,const QString& background){if(ratio(QColor(colors_[foreground]),QColor(colors_[background]))<4.5)colors_[foreground]=ratio(Qt::white,QColor(colors_[background]))>ratio(Qt::black,QColor(colors_[background]))?"#ffffff":"#000000";};
 // Preserve selected colors; only derive a readable rendered fallback below.
 QString css=QString::fromUtf8(R"CSS(
QMainWindow,QDialog {background:%base%;color:%text%;}
QWidget {color:%text%;font-family:"Segoe UI";font-size:12px;}
QWidget#root,QWidget#body {background:transparent;}
QScrollArea {background:%base%;}
QWidget#settingsPage,QScrollArea#settingsScroll {background:%panel%;}
QDialog#settingsDialog {border:2px solid %border%;}
QFrame#card {background:%panel%;border:1px solid %border%;border-radius:9px;}
QLabel {background:transparent;}
QMenu {background:%panel%;color:%panelText%;border:1px solid %border%;padding:4px;}
QMenu::item {color:%panelText%;background:transparent;padding:6px 16px;}
QMenu::item:selected {background:%active%;color:%buttonText%;}
QGroupBox {background:%panel%;color:%panelText%;border:2px solid %border%;border-radius:9px;margin-top:10px;padding:12px 8px 8px 8px;}
QGroupBox::title {subcontrol-origin:margin;left:10px;padding:0 4px;}
QGroupBox QLabel,QGroupBox QCheckBox {color:%panelText%;}
QFrame#card QLabel,QFrame#card QCheckBox,QWidget#settingsPage QLabel,QWidget#settingsPage QCheckBox {color:%panelText%;}
QLabel#title {font-size:24px;font-weight:750;}
QLabel#testVersion {font-size:11px;}
QPushButton[prominentAction="true"] {background:%auto%;color:%autoText%;font-weight:750;border:2px solid %auto%;padding:5px 10px;}
QPushButton[prominentAction="true"]:hover {background:%auto%;color:%autoText%;border-color:%text%;}
QLabel#callsign {font-family:"Consolas";font-size:17px;font-weight:800;letter-spacing:2px;color:#ff7900;}
QLabel#engineState {color:%accent%;font-weight:750;}
QLabel#metrics,QLabel#statusMessage {font-size:11px;}
QPushButton,QToolButton {background:%panel%;color:%panelText%;border:1px solid %border%;border-radius:5px;padding:5px 9px;}
QPushButton:hover,QToolButton:hover {border-color:%accent%;color:%panelText%;background:%panel%;}
QPushButton[settingsTab="true"]:checked {background:%active%;color:%buttonText%;font-weight:700;}
QPushButton:pressed,QToolButton:pressed {background:%active%;color:%buttonText%;}
QPushButton#startAudio {background:%active%;color:%buttonText%;font-weight:750;}
QPushButton:disabled,QToolButton:disabled {color:%muted%;background:%panel%;border-color:%border%;}
QComboBox,QDoubleSpinBox,QLineEdit,QPlainTextEdit {background:%input%;color:%inputText%;border:2px solid %border%;border-radius:4px;padding:2px 18px 2px 5px;min-height:20px;}
QDoubleSpinBox::up-arrow {image:url(:/icons/up.svg);width:9px;height:6px;}
QDoubleSpinBox::down-arrow {image:url(:/icons/down.svg);width:9px;height:6px;}
QDoubleSpinBox::up-button {width:17px;subcontrol-origin:border;subcontrol-position:top right;border-left:1px solid %border%;border-bottom:1px solid %border%;}
QDoubleSpinBox::down-button {width:17px;subcontrol-origin:border;subcontrol-position:bottom right;border-left:1px solid %border%;}
QComboBox:disabled,QDoubleSpinBox:disabled,QLineEdit:disabled {color:%muted%;background:%panel%;}
QComboBox QAbstractItemView {background:%panel%;color:%panelText%;selection-background-color:%active%;selection-color:%buttonText%;}
QTabBar::tab {background:%panel%;color:%panelText%;border:1px solid %border%;border-radius:5px;padding:5px 11px;margin-right:3px;}
QTabBar::tab:selected {background:%active%;color:%buttonText%;border-color:%active%;font-weight:700;}
QTabWidget::pane {border:1px solid %border%;background:%panel%;}
QSlider::groove:horizontal {height:4px;background:%border%;}
QSlider::sub-page:horizontal {background:%accent%;}
QSlider::handle:horizontal {background:%accent%;width:22px;height:22px;margin:-9px 0;border-radius:11px;}
QProgressBar {border:0;background:%border%;border-radius:3px;}
QProgressBar::chunk {background:%accent%;border-radius:3px;}
QCheckBox {background:transparent;spacing:5px;}
QCheckBox::indicator {width:13px;height:13px;border:1px solid %border%;border-radius:3px;background:%input%;}
QCheckBox::indicator:checked {background:%accent%;border-color:%accent%;image:url(:/icons/check.svg);}
QScrollBar:vertical {width:10px;background:%base%;}
QScrollBar::handle:vertical {background:%border%;min-height:25px;border-radius:4px;}
QToolTip {background:%panel%;color:%panelText%;border:1px solid %accent%;}
)CSS");
 QMap<QString,QString> palette=colors_;if(!palette.contains("active"))palette["active"]=palette["accent"];if(value("appearance/autoContrast").toBool()&&ratio(QColor(palette["buttonText"]),QColor(palette["active"]))<3.0)palette["buttonText"]=ratio(Qt::white,QColor(palette["active"]))>ratio(Qt::black,QColor(palette["active"]))?"#ffffff":"#000000";palette["input"]=QColor(colors_["panel"]).darker(120).name();palette["muted"]=QColor(colors_["text"]).darker(135).name();
 auto readable=[&](QColor background){QColor foreground(colors_["text"]);if(!value("appearance/autoContrast").toBool()||ratio(foreground,background)>=4.5)return foreground.name();return ratio(Qt::white,background)>ratio(Qt::black,background)?QString("#ffffff"):QString("#000000");};
 palette["autoText"]=readable(QColor(colors_["auto"]));palette["text"]=readable(QColor(colors_["base"]));palette["panelText"]=readable(QColor(colors_["panel"]));palette["inputText"]=readable(QColor(palette["input"]));
 for(auto i=palette.begin();i!=palette.end();++i)css.replace("%"+i.key()+"%",i.value());setStyleSheet(css);if(tabs_)tabs_->setMinimumSize(tabs_->sizeHint()+QSize(24,4));
 for(auto* plot:{scope_,scopeIn_})if(plot){plot->setTheme(QColor(colors_["signal"]),QColor(colors_["panel"]),QColor(palette["panelText"]),QColor(colors_["spectrum"]));plot->setWaterColors(QColor(colors_["waterLow"]),QColor(colors_["waterHigh"]));plot->setProperty("menuAccent",palette["active"]);plot->setProperty("menuText",palette["buttonText"]);plot->setProperty("menuBorder",palette["border"]);}scopeIn_->setGainColor(QColor(colors_["inputGain"]));scope_->setGainColor(QColor(colors_["outputGain"]));
 if(tabs_)tabs_->setColors(QColor(palette["active"]),QColor(palette["buttonText"]),QColor(palette["panel"]),QColor(palette["panelText"]),QColor(palette["border"]));if(chain_){chain_->setColors(QColor(palette["panel"]),QColor(palette["panelText"]));chain_->setFunctionColors(colors_);}if(tabs_)tabs_->setFunctionColors(colors_);
 for(auto* c:findChildren<QComboBox*>())if(c->property("compactNrChoice").toBool()){int width=0;for(int i=0;i<c->count();i++)width=std::max(width,c->fontMetrics().horizontalAdvance(c->itemText(i)));c->setFixedWidth(width+52);}
 for(auto* n:findChildren<QDoubleSpinBox*>()){
  QFontMetrics fm(n->font());int digits=std::max(fm.horizontalAdvance(n->locale().toString(n->minimum(),'f',n->decimals())),fm.horizontalAdvance(n->locale().toString(n->maximum(),'f',n->decimals())));
  n->setFixedWidth(std::clamp(digits+fm.horizontalAdvance("0")+34,64,140));
 }
 for(const auto& name:{"root","body"})if(auto* surface=dynamic_cast<MaterialSurface*>(findChild<QWidget*>(name)))surface->setMaterial(value("appearance/material").toInt(),QDir(QCoreApplication::applicationDirPath()).filePath(value("appearance/backgroundFile").toString()),QColor(colors_["base"]));
 updateFunctionFrames();
 for(auto* swatch:findChildren<QPushButton*>())if(swatch->property("colorKey").isValid()){auto c=QColor(colors_.value(swatch->property("colorKey").toString()));swatch->setText(c.name());swatch->setStyleSheet("background:"+c.name()+";color:"+readable(c)+";border:2px solid "+colors_["border"]+";border-radius:3px;");}
}
void MainWindow::setLanguage(const QString& language){
 if(!languages().contains(language))return;QCoreApplication::removeTranslator(&translator_);
 if(translator_.load(":/i18n/"+language+".qm"))QCoreApplication::installTranslator(&translator_);
 language_=language;retranslate();refreshHelp();
}
void MainWindow::retranslate(){
 if(routesToggle_)routesToggle_->setText(tx("Audio configuration"));
 for(auto* plot:{scope_,scopeIn_})if(plot)plot->setMonitorTitle(tx(plot->property("monitorTitle").toString()));
 for(auto* object:findChildren<QWidget*>()){
   auto source=object->property("sourceText");if(source.isValid()){
     if(auto* label=qobject_cast<QLabel*>(object))label->setText(tx(source.toString()));
     else if(auto* button=qobject_cast<QAbstractButton*>(object))button->setText(tx(source.toString()));
   }
   auto items=object->property("sourceItems");if(items.isValid())if(auto* combo=qobject_cast<QComboBox*>(object)){QSignalBlocker block(combo);auto strings=items.toStringList();for(int i=0;i<strings.size()&&i<combo->count();i++)combo->setItemText(i,tx(strings[i]));}
   auto tabs=object->property("sourceTabs");if(tabs.isValid())if(auto* widget=qobject_cast<QTabWidget*>(object)){auto names=tabs.toStringList();for(int i=0;i<names.size();i++)widget->setTabText(i,tx(names[i]));}
   if(object->objectName()=="settingsTabs")static_cast<SettingsPages*>(object)->setNames(object->property("sourceTabs").toStringList());
   auto tooltip=object->property("sourceTooltip");if(tooltip.isValid())object->setToolTip(tx(tooltip.toString()));
   auto title=object->property("sourceTitle");if(title.isValid())object->setWindowTitle(tx(title.toString()));
 }
}
void MainWindow::showSettings(const QString& section){
 if(settingsDialog_){navigateSettings(section);settingsDialog_->show();settingsDialog_->raise();settingsDialog_->activateWindow();return;}
 auto& dialog=*new GuardedSettings(this);settingsDialog_=&dialog;dialog.setAttribute(Qt::WA_DeleteOnClose);dialog.setWindowModality(Qt::NonModal);dialog.setModal(false);dialog.setObjectName("settingsDialog");dialog.setProperty("sourceTitle","Settings");dialog.setWindowTitle(tx("Settings"));dialog.resize(690,650);dialog.setMinimumSize(430,320);
 dialog.permitClose=[this,&dialog]{if(auto* focused=QApplication::focusWidget();focused&&dialog.isAncestorOf(focused))focused->clearFocus();auto now=settingsFingerprint();if(now==savedProfileState_)return true;QMessageBox question(QMessageBox::Question,tx("Profiles"),tx("As alterações ainda não foram guardadas num perfil."),QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,&dialog);question.setObjectName("unsavedProfileWarning");question.button(QMessageBox::Save)->setText("Guardar perfil");question.button(QMessageBox::Discard)->setText(tx("Fechar sem guardar perfil"));question.button(QMessageBox::Cancel)->setText("Continuar a editar");int answer=question.exec();if(answer==QMessageBox::Cancel)return false;if(answer==QMessageBox::Save){saveProfile(false);return savedProfileState_==settingsFingerprint();}return true;};
 auto* root=new QVBoxLayout(&dialog);auto* tabs=new SettingsPages;tabs->setObjectName("settingsTabs");root->addWidget(tabs);
 auto page=[&](const QString& title){auto* scroll=new QScrollArea;scroll->setObjectName("settingsScroll");scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);auto* content=new QWidget;content->setObjectName("settingsPage");auto* v=new QVBoxLayout(content);v->setContentsMargins(12,12,12,12);v->setSpacing(10);scroll->setWidget(content);tabs->addTab(scroll,tx(title));return v;};
 auto group=[&](QVBoxLayout* parent,const QString& title){auto* box=new QGroupBox(tx(title));box->setObjectName(title);auto* v=new QVBoxLayout(box);v->setSpacing(7);parent->addWidget(box);return v;};
 auto color=[&](QVBoxLayout* parent,const QString& key,const QString& name){auto* row=new QHBoxLayout;auto* label=textLabel(name);label->setMaximumWidth(260);row->addWidget(label);auto* choose=button("Choose color.");choose->setProperty("colorKey",key);choose->setMaximumWidth(140);row->addWidget(choose);row->addStretch();parent->addLayout(row);connect(choose,&QPushButton::clicked,&dialog,[this,key]{auto c=QColorDialog::getColor(QColor(colors_[key]),this,tx("Choose color."),QColorDialog::DontUseNativeDialog);if(c.isValid()){colors_[key]=c.name();applyTheme();}});};
 auto checkbox=[&](QVBoxLayout* parent,const QString& key,const QString& label){auto* c=caption(new QCheckBox,label);c->setObjectName("settings/"+key);c->setChecked(value(key).toBool());c->setEnabled(controls_[key]->isEnabled());c->setToolTip(controls_[key]->toolTip());parent->addWidget(c);connect(c,&QCheckBox::toggled,&dialog,[this,key](bool on){if(!controls_[key]->isEnabled())return;setValue(key,on);applyControls();applyTheme();});return c;};
 auto numeric=[&](QVBoxLayout* parent,const QString& key,const QString& label){auto* source=qobject_cast<QDoubleSpinBox*>(controls_[key]);auto* n=new Numeric;n->setObjectName("settings/"+key);n->setRange(source->minimum(),source->maximum());n->setDecimals(source->decimals());n->setSingleStep(source->singleStep());n->setValue(source->value());n->setToolTip(source->toolTip());auto* row=new QHBoxLayout;row->addWidget(textLabel(label),1);row->addWidget(n);parent->addLayout(row);connect(n,QOverload<double>::of(&QDoubleSpinBox::valueChanged),&dialog,[this,key](double x){if(!controls_[key]->isEnabled())return;setValue(key,x);applyControls();});return n;};
 auto combo=[&](QVBoxLayout* parent,const QString& key,const QString& label){auto* source=qobject_cast<QComboBox*>(controls_[key]);auto* c=new QComboBox;c->setObjectName("settings/"+key);for(int i=0;i<source->count();i++)c->addItem(source->itemText(i),source->itemData(i));c->setCurrentIndex(source->currentIndex());c->setEnabled(source->isEnabled());c->setToolTip(source->toolTip());auto* row=new QHBoxLayout;row->addWidget(textLabel(label),1);row->addWidget(c);parent->addLayout(row);connect(c,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[this,key,c](int){if(!controls_[key]->isEnabled())return;setValue(key,c->currentData());applyControls();});return c;};
 QStringList names={"General","Appearance and colors","Language","Visualizations","Profiles","Gravação","Advanced / Diagnostics"};tabs->setProperty("sourceTabs",names);
 auto* general=page(names[0]);general->addWidget(new QLabel(tx("Ham DSP Studio · %1 · compilado %2").arg(nrVersion(),nrBuildStamp())));{const QString folder=userDir_.isEmpty()?configDir_:userDir_;{auto* where=new QLabel(tx("As definições (entrada, saída e todas as opções) são guardadas sozinhas ao fechar, em:")+"\n"+QDir::toNativeSeparators(folder)+"\n"+tx("Os perfis ficam na subpasta Perfis. Novas versões usam a mesma pasta."));where->setWordWrap(true);general->addWidget(where);}auto* open=button("Abrir pasta das definições");open->setObjectName("openSettingsFolder");general->addWidget(open);connect(open,&QPushButton::clicked,this,[folder]{QDesktopServices::openUrl(QUrl::fromLocalFile(folder));});}general->addWidget(textLabel("Settings and JSON profiles are portable. Audio never starts automatically."));checkbox(general,"ui/tooltips","Show parameter help balloons");{auto* panels=group(general,"Painéis na janela principal");panels->addWidget(textLabel("Esconder um painel não desliga a função: o que estiver ligado continua a funcionar."));const QList<QPair<QString,QString>> shown={{"notch","Notch"},{"nb","NB adaptativo"},{"tune","Sintonia SSB"},{"nr","Filtros NR"},{"leveler","RX Leveler"},{"gate","Soft output gate"},{"agc","AGC WDSP"}};for(const auto& p:shown)checkbox(panels,"ui/panel/"+p.first,p.second);auto* filters=group(general,"Filtros NR visíveis");filters->addWidget(textLabel("O OFF aparece sempre, e o filtro em uso só desaparece quando se escolher outro. O AUTO continua a poder usar qualquer filtro."));const QList<QPair<QString,QString>> nrTabs={{"auto","AUTO"},{"nr","NR"},{"nr2","NR2+"},{"nr3","NR3"},{"nr4","NR4"},{"nr5","NR5"},{"nr6","NR5+"}};for(const auto& t:nrTabs)checkbox(filters,"ui/nrtab/"+t.first,t.second);auto* updates=group(general,"Versões novas");checkbox(updates,"update/check","Procurar versões novas no GitHub uma vez por dia");auto* now=button("Procurar agora");now->setObjectName("checkUpdateNow");updates->addWidget(now);connect(now,&QPushButton::clicked,this,[this]{checkForUpdate(true);});}general->addStretch();
 auto* appearance=page(names[1]);auto* schemes=new QComboBox;QStringList schemeNames={"Orange and black","SDR turquoise","Midnight blue","Graphite"};for(const auto& name:schemeNames)schemes->addItem(tx(name));schemes->setProperty("sourceItems",schemeNames);appearance->addWidget(schemes);checkbox(appearance,"appearance/autoContrast","Automatic text contrast");
 auto* backgrounds=group(appearance,"Fundos e bordas");
 auto* materialChoice=combo(backgrounds,"appearance/material","Material do fundo");connect(materialChoice,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[this]{applyTheme();});
 auto* importBackground=button("Carregar imagem de fundo…");importBackground->setObjectName("importBackground");backgrounds->addWidget(importBackground);
 connect(importBackground,&QPushButton::clicked,&dialog,[this]{QString path=QFileDialog::getOpenFileName(this,"Escolher fundo",{},"Imagens (*.png *.jpg *.jpeg *.bmp *.webp)");if(path.isEmpty())return;QImageReader reader(path);QSize size=reader.size();if(!size.isValid()||qint64(size.width())*size.height()>40000000){status_->setText(tx("Imagem de fundo inválida ou maior que 40 megapíxeis."));return;}reader.setAutoTransform(true);reader.setScaledSize(size.scaled(1920,1080,Qt::KeepAspectRatio));QImage image=reader.read();if(image.isNull()){status_->setText(reader.errorString());return;}QByteArray pixels(reinterpret_cast<const char*>(image.constBits()),image.sizeInBytes());QString relative="backgrounds/"+QString::fromLatin1(QCryptographicHash::hash(pixels,QCryptographicHash::Sha256).toHex().left(20))+".png";QString full=QCoreApplication::applicationDirPath()+"/"+relative;QDir().mkpath(QFileInfo(full).path());if(!image.save(full,"PNG")){status_->setText(tx("Não foi possível guardar o fundo na pasta portable."));return;}setValue("appearance/backgroundFile",relative);setValue("appearance/material",7);applyTheme();});
for(auto key:{"base","panel","border"})color(backgrounds,key,key==QString("base")?"Main background":key==QString("panel")?"Panel background":"Borders");
 auto* texts=group(appearance,"Texto e botões");color(texts,"text","Text and labels");color(texts,"buttonText","Active button text");color(texts,"active","Active button background");color(texts,"accent","Accent / highlights");
 auto* nr=group(appearance,"Filtros NR e AUTO");for(auto key:{"nr","nr2","nr3","nr4","nr5","nr6","auto"})color(nr,key,QString(key).toUpper());
 auto* processing=group(appearance,"Processamento áudio");color(processing,"agc","AGC WDSP");color(processing,"leveler","RX Leveler");auto* taps=group(appearance,"Entrada e saída");color(taps,"inputGain","Input gain");color(taps,"outputGain","Output gain");
 connect(schemes,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[this](int i){restoreTheme();if(i==1){colors_["base"]="#0b101a";colors_["panel"]="#172435";colors_["accent"]="#41dbb8";}if(i==2){colors_["base"]="#090d19";colors_["panel"]="#152541";colors_["accent"]="#3c9cfa";}if(i==3){colors_["base"]="#131416";colors_["panel"]="#292b2e";colors_["accent"]="#b6c2ce";}colors_["active"]=colors_["accent"];colors_["signal"]=colors_["accent"];colors_["spectrum"]=colors_["accent"];applyTheme();});auto* original=button("Restore original theme");appearance->addWidget(original);connect(original,&QPushButton::clicked,&dialog,[this]{restoreTheme();applyTheme();});appearance->addStretch();
 auto* languagePage=page(names[2]);auto* language=new QComboBox;const QStringList nativeNames={"Português (Portugal)","English","Français","Español","Deutsch","Italiano","Nederlands","Polski"};auto codes=languages();for(int i=0;i<codes.size();i++)language->addItem(QIcon(":/flags/"+codes[i]+".svg"),nativeNames[i],codes[i]);language->setCurrentIndex(codes.indexOf(language_));languagePage->addWidget(language);connect(language,QOverload<int>::of(&QComboBox::currentIndexChanged),&dialog,[this,language](int){setLanguage(language->currentData().toString());});languagePage->addStretch();
 auto* visual=page(names[3]);visual->addWidget(textLabel("AF spectra show demodulated audio in Hz and dBFS per bin, not RF or I/Q."));
 auto* monitor=group(visual,"Monitores e dimensoes");combo(monitor,"visual/layout","Monitores");combo(monitor,"visual/channel","Canal");numeric(monitor,"visual/height","Altura dos monitores (px)");checkbox(monitor,"visual/peakInput","Peak na entrada");checkbox(monitor,"visual/peakOutput","Peak na saída");
 auto* time=group(visual,"Osciloscópio e envelope");color(time,"signal","Waveform color");combo(time,"visual/amplitudeZoom","Amplitude zoom");
 auto* spectrum=group(visual,"FFT e Panadapter AF — espectro");color(spectrum,"spectrum","Spectrum color");combo(spectrum,"visual/fft","FFT");combo(spectrum,"visual/window","Window");numeric(spectrum,"visual/smoothing","FFT smoothing");numeric(spectrum,"visual/floor","Amplitude minimum (dBFS)");numeric(spectrum,"visual/ceiling","Amplitude maximum (dBFS)");
 auto* bars=group(visual,"Barras de frequência");combo(bars,"visual/barStyle","Barras");checkbox(bars,"visual/barGradient","Cores por nível");checkbox(bars,"visual/barAuto","Cores automáticas");bars->addWidget(new QLabel(tx("Auto: cores relativas ao fundo e máximo, por monitor. O eixo e os níveis continuam em dBFS absolutos.")));
 auto* water=group(visual,"Waterfall e histórico do Panadapter AF");combo(water,"visual/palette","Paleta");numeric(water,"visual/waterSpeed","Velocidade (linhas/s)");color(water,"waterLow","Waterfall: cor de fundo");color(water,"waterHigh","Waterfall: cor dos picos");auto* waterAuto=checkbox(water,"visual/waterAuto","Waterfall automático");auto* low=numeric(water,"visual/waterFloor","Waterfall mínimo (dBFS)");auto* high=numeric(water,"visual/waterCeiling","Waterfall máximo (dBFS)");low->setEnabled(!waterAuto->isChecked());high->setEnabled(!waterAuto->isChecked());connect(waterAuto,&QCheckBox::toggled,&dialog,[low,high](bool on){low->setEnabled(!on);high->setEnabled(!on);});
 auto* vu=group(visual,"VU analógico e digital");vu->addWidget(new QLabel(tx("Retro 16:9; movimento amortecido. Arrastar o canto inferior direito para redimensionar.")));visual->addStretch();
 auto* profiles=page(names[4]);auto* list=new QComboBox;auto reload=[this,list]{list->clear();list->addItems(QDir(profileDir()).entryList({"*.json"},QDir::Files,QDir::Name));};reload();profiles->addWidget(list);for(auto action:{"Save profile","Save profile as","Load profile","Restore all defaults"}){auto* b=button(action);profiles->addWidget(b);QString a=action;if(a=="Save profile"||a=="Save profile as")connect(b,&QPushButton::clicked,&dialog,[this,a,reload]{saveProfile(a=="Save profile as");reload();});if(a=="Load profile"){b->setProperty("idleAudioOnly",true);b->setEnabled(!audio_->running());connect(b,&QPushButton::clicked,&dialog,[this,list]{if(audio_->running())return;if(list->currentIndex()>=0)loadProfileFile(profileDir()+"/"+list->currentText());});}if(a=="Restore all defaults"){b->setProperty("idleAudioOnly",true);b->setEnabled(!audio_->running());connect(b,&QPushButton::clicked,&dialog,[this]{if(audio_->running())return;loading_=true;for(auto i=defaults_.begin();i!=defaults_.end();++i)setValue(i.key(),i.value());selectMode(0);loading_=false;restoreTheme();setLanguage("pt_PT");applyTheme();applyControls();});}}profiles->addStretch();
 auto* recording=page(names[5]);auto* rec=group(recording,"Ficheiros de áudio");combo(rec,"recording/taps","Gravar");combo(rec,"recording/format","Formato");combo(rec,"recording/bitrate","Qualidade MP3");checkbox(rec,"recording/sync","Compensar atraso entre IN e OUT");combo(rec,"recording/timePreset","Duração máxima");numeric(rec,"recording/maxMinutes","Duração personalizada (min)");numeric(rec,"recording/freePercent","Reserva mínima de disco (%)");numeric(rec,"recording/freeMB","Reserva mínima de disco (MB)");combo(rec,"recording/bits","Precisão WAV/FLAC");combo(rec,"recording/channels","Canais");auto* folder=new QLineEdit(value("recording/folder").toString());folder->setEnabled(!audio_->recorder().active());folder->setToolTip(tx("Pasta relativa à aplicação; não usar caminhos absolutos nem '..'."));rec->addWidget(new QLabel(tx("Pasta dentro do programa")));rec->addWidget(folder);connect(folder,&QLineEdit::editingFinished,&dialog,[this,folder]{if(audio_->recorder().active())return;QString f=folder->text().trimmed().replace('\\','/');if(f.isEmpty()||QDir::isAbsolutePath(f)||f.split('/').contains("..")){folder->setText(value("recording/folder").toString());return;}setValue("recording/folder",f);});auto* openFolder=button("Abrir pasta das gravações");rec->addWidget(openFolder);connect(openFolder,&QPushButton::clicked,&dialog,[this]{QDir().mkpath(recordingDirectory());QDesktopServices::openUrl(QUrl::fromLocalFile(recordingDirectory()));});auto* estimate=new QLabel;estimate->setObjectName("recordingEstimate");estimate->setWordWrap(true);rec->addWidget(estimate);auto* info=new QLabel(tx("WAV e FLAC preservam as amostras quantizadas. MP3 grava comprimido a 48 kHz; o bitrate é o total por ficheiro, partilhado pelos canais. Dois ficheiros duplicam aproximadamente o espaço. No estéreo IN/OUT, cada tap é convertido para mono. A compensação usa identidades de amostras e atraso declarado pelos DSP: não mede o rádio ou o hardware por loopback e pode deixar diferenças transitórias nas mudanças de NR. Pausa retoma os mesmos ficheiros. Disco verificado a cada 2 s; WAV limitado a 4 GiB por ficheiro."));info->setWordWrap(true);rec->addWidget(info);recording->addStretch();
 auto* diagnostics=page(names[6]);auto* latency=new QLabel;latency->setObjectName("diagnosticLatency");latency->setStyleSheet("font-size:18px;font-weight:700;");diagnostics->addWidget(latency);numeric(diagnostics,"ui/latencyWarning","Aviso de latência (ms)");auto* loadTitle=new QLabel;loadTitle->setObjectName("dspLoadTitle");diagnostics->addWidget(loadTitle);auto* load=new DspLoadGraph(&dspHistory_,&dspFilter_);diagnostics->addWidget(load);auto* detail=new QPlainTextEdit;detail->setReadOnly(true);diagnostics->addWidget(detail);
 auto refresh=[this,detail,latency,load,loadTitle]{auto s=audio_->stats();{double sum=0;int n=0;for(int i=dspHistory_.size()-1;i>=0&&n<10;i--,n++)sum+=dspHistory_[i];loadTitle->setText(n?tx("Carga do DSP agora: %1% (média de %2 s). Gráfico dos últimos 5 minutos; em cima, a média de cada filtro.").arg(sum/n,0,'f',1).arg(n):tx("Carga do DSP: começa a ser registada quando o áudio está a correr."));}load->update();latency->setText(tx("Estimated latency")+QString(": %1 ms").arg(audio_->running()?latencyDisplay_:0,0,'f',0));detail->setPlainText(QString(nrVersion())+" · compilado "+nrBuildStamp()+QString(" · Qt %1\nInput callback CPU: %2%\nOutput callback CPU: %3%\nDSP processing / audio (250 ms mean): %4%\nDriver input: %5 ms\nDriver output: %6 ms\nQueues input/output: %7 / %8 ms\nDeclared algorithm/worker: %9 ms\nEstimated instantaneous: %10 ms\nRound-trip measured: NO\nInput frames lost: %11\nOutput starvation callbacks: %12\nPortAudio overflow/underflow: %13 / %14\nDSP faults: %15\nFFT thread: %16 ms\nAdaptive clock SRC: active\nRecording dropped frames: %17\nRecording error: %18").arg(qVersion()).arg(s.inputCpuPercent).arg(s.outputCpuPercent).arg(s.dspCpuPercent).arg(s.driverInputMs).arg(s.driverOutputMs).arg(s.inputRingMs).arg(s.outputRingMs).arg(s.algorithmMs).arg(s.estimateLatencyMs).arg(s.lostInputFrames).arg(s.outputUnderflowCallbacks).arg(s.portAudioInputOverflowCallbacks).arg(s.portAudioOutputUnderflowCallbacks).arg(audio_->dspFaults()).arg(scope_->computeMs()).arg(audio_->recorder().dropped()).arg(audio_->recorder().fault())+QString("\nDSP last / peak block: %1 / %2 ms\nDSP block in progress: %3 ms\nNR5 stereo parallel available: %4\nRecovered old frames input/output: %5 / %6\nOutput frames lost: %7").arg(s.dspLastBlockMs).arg(s.dspPeakBlockMs).arg(s.dspInFlightMs).arg(s.nr5StereoParallelReady?"YES":"NO").arg(s.recoveredInputFrames).arg(s.recoveredOutputFrames).arg(s.lostOutputFrames));};refresh();auto updateEstimate=[this,estimate]{int format=value("recording/format").toInt(),taps=value("recording/taps").toInt(),channels=taps==4?2:value("recording/channels").toInt(),files=taps==3?2:1;double mb=format==2?value("recording/bitrate").toDouble()*.45*files:value("audio/rate").toDouble()*channels*value("recording/bits").toInt()/8*3600/1e6*files;estimate->setText(format==1?tx("FLAC: qualidade sem perdas; tamanho variável conforme o áudio. O ruído pode reduzir a compressão."):tx("Espaço aproximado por hora: %1 MB no total (%2 ficheiro(s)).").arg(mb,0,'f',1).arg(files));};updateEstimate();auto* timer=new QTimer(&dialog);connect(timer,&QTimer::timeout,&dialog,updateEstimate);connect(timer,&QTimer::timeout,&dialog,refresh);timer->start(500);
 auto* close=new QDialogButtonBox(QDialogButtonBox::Close);close->button(QDialogButtonBox::Close)->setText(tx("Close"));connect(close,&QDialogButtonBox::rejected,&dialog,&QDialog::accept);root->addWidget(close);connect(&dialog,&QDialog::finished,this,[this]{saveSession();});
 // Keep mirrors current while the main window remains usable. Blocked updates never feed back into DSP controls.
 connect(timer,&QTimer::timeout,&dialog,[this,&dialog,folder]{for(auto i=controls_.begin();i!=controls_.end();++i){auto* copy=dialog.findChild<QWidget*>("settings/"+i.key());if(!copy)continue;copy->setEnabled(i.value()->isEnabled());if(copy->hasFocus()||copy->isAncestorOf(QApplication::focusWidget()))continue;QSignalBlocker block(copy);if(auto* n=qobject_cast<QDoubleSpinBox*>(copy))n->setValue(value(i.key()).toDouble());else if(auto* c=qobject_cast<QComboBox*>(copy))c->setCurrentIndex(c->findData(value(i.key())));else if(auto* c=qobject_cast<QCheckBox*>(copy))c->setChecked(value(i.key()).toBool());}folder->setEnabled(!audio_->recorder().active());if(!folder->hasFocus())folder->setText(value("recording/folder").toString());for(auto* b:dialog.findChildren<QPushButton*>())if(b->property("idleAudioOnly").toBool())b->setEnabled(!audio_->running());auto* lo=dialog.findChild<QWidget*>("settings/visual/waterFloor");auto* hi=dialog.findChild<QWidget*>("settings/visual/waterCeiling");if(lo&&hi){lo->setEnabled(!value("visual/waterAuto").toBool());hi->setEnabled(!value("visual/waterAuto").toBool());}});
 applyTheme();dialog.show();navigateSettings(section);
}

void MainWindow::navigateSettings(const QString& section){
 if(!settingsDialog_||section.isEmpty())return;auto* tabs=static_cast<SettingsPages*>(settingsDialog_->findChild<QWidget*>("settingsTabs"));int page=3;QString group;
 if(section=="appearance/input"){page=1;group="Entrada e saída";}else if(section=="recording")page=5;else if(section=="diagnostics")page=6;
 else if(section=="visual/bars")group="Barras de frequência";else if(section=="visual/water")group="Waterfall e histórico do Panadapter AF";else if(section=="visual/spectrum")group="FFT e Panadapter AF - espectro";else if(section=="visual/time")group="Osciloscópio e envelope";else if(section=="visual/vu")group="VU analógico e digital";else group="Monitores e dimensoes";
 tabs->selectPage(page);if(group.isEmpty())return;QPointer<QDialog> dialog=settingsDialog_;QTimer::singleShot(0,dialog,[dialog,group]{if(!dialog)return;auto* target=dialog->findChild<QGroupBox*>(group);if(!target)return;auto* parent=target->parentWidget();while(parent&&!qobject_cast<QScrollArea*>(parent))parent=parent->parentWidget();if(auto* scroll=qobject_cast<QScrollArea*>(parent))scroll->ensureWidgetVisible(target,8,8);target->setFocus(Qt::OtherFocusReason);});
}

bool MainWindow::runUiTests(const QString& directory){
 QDir().mkpath(directory);for(auto* timer:findChildren<QTimer*>())timer->stop();QJsonArray checks;bool success=true;
 auto check=[&](QString name,bool passed){checks.append(QJsonObject{{"name",name},{"passed",passed}});success&=passed;};
 routeLock(true);check("Gains remain visible and enabled when routes collapse",gainArea_->isVisible()&&gainIn_->isEnabled()&&gainOut_->isEnabled()&&!routes_->isVisible());
 for(const auto& key:{"agc/enabled","agc/position","agc/attack","auto/enabled","auto/weak","auto/strong","audio/bandwidth","nr5/model"})check(QString("Live control enabled: ")+key,controls_[key]->isEnabled());
 check("Route selectors locked",!input_->isEnabled()&&!controls_["audio/rate"]->isEnabled()&&!controls_["audio/buffer"]->isEnabled());routeLock(false);
 {auto& rec=audio_->recorder();QString stamp=QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss-zzz");bool opened=rec.start(std::filesystem::path((directory+"/Recording_UI").toStdWString()),stamp.toStdString(),3,48000,16,2);check("Recording UI opens paired synthetic taps",opened);if(opened){for(int tap=0;tap<2;tap++)if(rec.beginTap(tap)){for(int i=0;i<257;i++)rec.push(tap,.1f,.2f);rec.endTap();}updateRecording();check("Recording indicator is red and format controls lock",record_->styleSheet().contains("#ba232b")&&recordStop_->isEnabled()&&!controls_["recording/bits"]->isEnabled());auto first=rec.path(0);recordPause_->click();check("Pause preserves open recording",rec.paused()&&rec.path(0)==first);check("Continue button blinks with pause colour",recordPause_->text()==tx("Continuar")&&recordPause_->styleSheet().contains("#cc8a15"));{QEventLoop loop;QTimer::singleShot(1050,&loop,&QEventLoop::quit);loop.exec();}updateRecording();check("Continue colour turns off on the following second",rec.paused()&&recordPause_->styleSheet().isEmpty());recordPause_->click();check("Resume uses same recording",!rec.paused()&&rec.path(0)==first);record_->click();check("REC second click finalizes both WAVs without changing engine",!rec.active()&&rec.frames(0)==257&&rec.frames(1)==257&&rec.fault()==0&&!audio_->running());}}

 selectMode(6);{QEventLoop settle;QTimer::singleShot(100,&settle,&QEventLoop::quit);settle.exec();}grab().save(directory+"/NR6.png");check("NR6 selects manual DSP with its own page",mode_==6&&parameters_->currentIndex()==6);check("NR6 controls separate from NR5",controls_.contains("nr6/preserve")&&value("nr5/alpha").toDouble()==1.15);
 check("NR3 includes bundled small and large choices",qobject_cast<QComboBox*>(controls_["nr3/model"])->findData(2)>=0&&qobject_cast<QComboBox*>(controls_["nr3/model"])->findData(3)>=0);
 for(int model:{2,3}){setValue("nr3/model",model);check(QString("Bundled NR3 model exists %1").arg(model),QFileInfo::exists(modelPath()));}setValue("nr3/model",0);
 for(const auto& key:{"nr6/lowHz","nr6/highHz","nr6/highProtect","nr6/highStart","nr6/spectralSmooth","nr6/bass","nr6/treble"})check(QString("NR6 spectral control present: ")+key,controls_.contains(key)&&!controls_[key]->toolTip().isEmpty());

 for(int material=0;material<=6;material++){setValue("appearance/material",material);applyTheme();if(material==1){QApplication::processEvents();grab().save(directory+"/Carbono.png");}check(QString("Background material renders %1").arg(material),!centralWidget()->grab().isNull());}
 setValue("appearance/material",0);applyTheme();
 selectMode(5);QApplication::processEvents();
 check("NR5 tab is fully visible without scroll buttons",!tabs_->usesScrollButtons()&&tabs_->rect().contains(tabs_->tabRect(6)));
 auto originalColors=colors_;colors_["active"]="#1478c8";colors_["buttonText"]="#fdfdfd";colors_["spectrum"]="#36d686";applyTheme();
 check("Active button colors survive theme application",colors_["active"]=="#1478c8"&&colors_["buttonText"]=="#fdfdfd");
 restoreGeometrySafe(QJsonObject{{"x",-30000},{"y",-30000},{"width",1800},{"height",1200}});QApplication::processEvents();
 check("Off-screen saved geometry recovers below screen top",geometry().top()>=screen()->availableGeometry().top()+24);
 colors_=originalColors;applyTheme();
 for(const auto& key:{"nr5/maxGain","nr5/knee","nr5/attack","nr5/release","leveler/boost","leveler/attack","auto/margin"}){
   auto* field=qobject_cast<QDoubleSpinBox*>(controls_[key]);double before=field->value();field->setFocus();QWheelEvent wheel(QPointF(field->rect().center()),QPointF(field->mapToGlobal(field->rect().center())),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);QApplication::sendEvent(field,&wheel);
   check(QString("Wheel increment: ")+key,std::abs(field->value()-before-field->singleStep())<1e-6);field->setValue(before);
 }
 auto saved=profile();
 // All custom colors must survive serialization and application, not just factory colors.
 auto custom=saved;QJsonObject customColors{{"base","#101722"},{"panel","#202b38"},{"accent","#f0a020"},{"active","#1468a8"},{"buttonText","#fff5dd"},{"border","#4b6178"},{"text","#edf1f7"},{"signal","#3ce9ab"},{"spectrum","#e054be"}};
 custom["colors"]=customColors;QString customError;
 check("All nine custom profile colors restore",applyProfile(custom,&customError)&&profile()["colors"].toObject().value("active")==customColors.value("active"));
 {QSaveFile fixture(directory+"/custom-colors-profile.json");if(fixture.open(QIODevice::WriteOnly)){fixture.write(QJsonDocument(profile()).toJson());check("Custom colors written to portable JSON",fixture.commit());}else check("Custom colors written to portable JSON",false);}
 auto legacy=custom;legacy["version"]="13";auto legacyFields=legacy["settings"].toObject();legacyFields["nr5/floor"]=-80;legacy["settings"]=legacyFields;
 check("Legacy Mask Floor migration preserves colors",applyProfile(legacy,&customError)&&value("nr5/floor").toDouble()==-60&&profile()["colors"].toObject().value("active")==customColors.value("active"));
 auto invalid=legacy;invalid["version"]="14";check("V23 rejects out-of-range Mask Floor",!applyProfile(invalid,&customError));
 applyProfile(saved,&customError);
 auto clickTab=[&](int tab){QPointF local=tabs_->tabRect(tab).center(),global=tabs_->mapToGlobal(local.toPoint());QMouseEvent press(QEvent::MouseButtonPress,local,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QMouseEvent release(QEvent::MouseButtonRelease,local,global,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);QApplication::sendEvent(tabs_,&press);QApplication::sendEvent(tabs_,&release);QApplication::processEvents();};
 setValue("auto/enabled",true);applyControls();clickTab(0);check("OFF suspends AUTO and preserves pair",value("auto/enabled").toBool()&&autoPaused_);
 clickTab(1);check("AUTO resumes after OFF",value("auto/enabled").toBool()&&!autoPaused_&&parameters_->currentIndex()==7);
 clickTab(6);check("NR5 settings preserve active AUTO",value("auto/enabled").toBool()&&parameters_->currentIndex()==5);
 clickTab(1);check("First AUTO click from NR5 only opens settings",value("auto/enabled").toBool()&&parameters_->currentIndex()==7);
 clickTab(1);check("Second selected AUTO click disables without closing settings",!value("auto/enabled").toBool()&&parameters_->currentIndex()==7);
 clickTab(3);check("Manual NR2 selects after AUTO deactivation",!value("auto/enabled").toBool()&&mode_==2&&parameters_->currentIndex()==2);
 clickTab(1);check("AUTO re-enables while disabled",value("auto/enabled").toBool()&&parameters_->currentIndex()==7);
 clickTab(1);clickTab(6);check("Manual NR5 selects after second AUTO click",!value("auto/enabled").toBool()&&mode_==5);
 clickTab(1);{QPointF local=tabs_->tabRect(1).center(),global=tabs_->mapToGlobal(local.toPoint());QMouseEvent dbl(QEvent::MouseButtonDblClick,local,global,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);QApplication::sendEvent(tabs_,&dbl);}check("Rapid second AUTO click also disables",!value("auto/enabled").toBool()&&parameters_->currentIndex()==7);
 clickTab(1);setValue("auto/enabled",false);clickTab(3);check("Manual click wins a pending checkbox-off state",!value("auto/enabled").toBool()&&!autoPaused_&&mode_==2);
 clickTab(1);clickTab(0);clickTab(3);check("OFF then NR2 activates manual immediately",!autoPaused_&&!value("auto/enabled").toBool()&&mode_==2);clickTab(1);
 // Validate the same user path against AudioEngine and the original DLLs, without a device stream.
 check("Prepare real DSP for UI/manual transition regression",audio_->prepareOffline(48000));
 auto advance=[&]{for(int n=0;n<36;n++){float block[512];for(int i=0;i<256;i++)block[2*i]=block[2*i+1]=float(0.01*std::sin(2*3.141592653589793*700*(n*256+i)/48000));audio_->processOfflineBlock(block,256);}};
 advance();check("Real worker enters AUTO",audio_->stats().autoConfigured&&(audio_->stats().activeMode==2||audio_->stats().activeMode==5||audio_->stats().activeMode==6));
 clickTab(1);advance();check("Real worker leaves AUTO when selected tab is clicked again",!audio_->stats().autoConfigured&&!audio_->stats().autoSuspended);
 clickTab(6);advance();check("Real worker applies manual NR5 after AUTO off",audio_->stats().activeMode==5&&!audio_->stats().autoConfigured);
 clickTab(3);advance();check("Real worker applies manual NR2 without touching AUTO checkbox",audio_->stats().activeMode==2&&!audio_->stats().autoConfigured);
 clickTab(1);advance();clickTab(0);advance();check("Real worker AUTO bypass reaches OFF",audio_->stats().activeMode==0&&audio_->stats().autoSuspended);
 clickTab(6);advance();check("OFF then NR5 enters real manual DSP directly",audio_->stats().activeMode==5&&!audio_->stats().autoConfigured&&!audio_->stats().autoSuspended);
 for(int tab:{2,3,4,5,6,7}){clickTab(1);advance();clickTab(0);advance();clickTab(tab);advance();check(QString("AUTO OFF then manual NR tab %1").arg(tab),audio_->stats().activeMode==tab-1&&!audio_->stats().autoConfigured&&!audio_->stats().autoSuspended);}
 auto* autoCheck=qobject_cast<QCheckBox*>(controls_["auto/enabled"]);autoCheck->setChecked(false);clickTab(6);advance();check("Checkbox off after AUTO/OFF cannot freeze manual NR5",audio_->stats().activeMode==5&&!audio_->stats().autoConfigured&&!audio_->stats().autoSuspended);
 autoCheck->setChecked(true);advance();autoCheck->setChecked(false);clickTab(6);advance();check("Already-selected NR5 click works after checkbox deactivation",audio_->stats().activeMode==5&&!audio_->stats().autoConfigured);
 setValue("gate/enabled",true);setValue("gate/threshold",-10);applyControls();advance();advance();check("Gate enables on the real worker without restart",audio_->stats().gateEnabled&&audio_->stats().gateGainDb< -1);
 setValue("gate/enabled",false);applyControls();advance();advance();check("Gate disables smoothly without restarting the worker",!audio_->stats().gateEnabled&&std::abs(audio_->stats().gateGainDb)<.01);
 check("Gate settings are present in portable JSON profiles",profile()["settings"].toObject().contains("gate/threshold")&&profile()["settings"].toObject().contains("gate/hold"));
 audio_->relearnNoise();{float b[512];std::fill_n(b,512,.001f);audio_->processOfflineBlock(b,256);}check("Relearn request resets acquisition on worker thread",audio_->stats().noiseAcquisition==1);
 check("Application icon loaded from embedded resource",!QApplication::windowIcon().isNull());
 // Fold presentation must never change the real worker's processing state.
 for(const auto& id:{"nr","leveler","agc","gate"}){
  QString key="ui/collapsed/"+QString(id);auto* fold=qobject_cast<QToolButton*>(controls_[key]);check("Fold arrow exists: "+key,fold!=nullptr);if(!fold)continue;
  auto* details=qobject_cast<QWidget*>(fold->property("foldBody").value<QObject*>());
  for(bool enabled:{false,true}){
   if(QString(id)=="nr"){setValue("auto/enabled",false);autoWasConfigured_=false;autoPaused_=false;selectMode(enabled?5:0);}
   else setValue(QString(id)+"/enabled",enabled);
   applyControls();advance();auto before=audio_->stats();
   fold->setChecked(true);QApplication::processEvents();advance();auto after=audio_->stats();
   check("Fold hides only settings: "+key+QString::number(enabled),details->isHidden()&&fold->isVisible()&&before.activeMode==after.activeMode&&before.agcEnabled==after.agcEnabled&&before.gateEnabled==after.gateEnabled);
   fold->setChecked(false);QApplication::processEvents();check("Unfold also works while disabled: "+key+QString::number(enabled),!details->isHidden());
  }
 }
 setValue("leveler/enabled",false);setValue("agc/enabled",false);setValue("gate/enabled",false);applyControls();
 check("Transition sequence has zero DSP faults",audio_->dspFaults()==0);audio_->stop();
 tabs_->setActual(3);selectMode(5);check("Audible filter color is independent of parameter page",tabs_->actual()==3&&tabs_->currentIndex()==6);
 auto* helpControl=controls_["nr5/maxGain"];refreshHelp();check("Help includes real function and limits",helpControl->toolTip().contains(tx("Minimum"))&&helpControl->toolTip().contains(tx("Maximum"))&&helpControl->toolTip().contains("24"));
 setValue("ui/tooltips",false);QHelpEvent helpEvent(QEvent::ToolTip,helpControl->rect().center(),helpControl->mapToGlobal(helpControl->rect().center()));QApplication::sendEvent(helpControl,&helpEvent);check("Help balloons can be suppressed",!QToolTip::isVisible());setValue("ui/tooltips",true);
 selectMode(7);QApplication::processEvents();{QEventLoop settle;QTimer::singleShot(100,&settle,&QEventLoop::quit);settle.exec();}grab().save(directory+"/V23_AUTO.png");
 auto* nrFrame=parameters_->parentWidget()->parentWidget();
 auto* relearn=findChild<QPushButton*>("relearnNoise");
 check("Relearn is a highlighted action beside NR tabs",relearn&&relearn->property("prominentAction").toBool()&&relearn->parentWidget()==tabs_->parentWidget()&&(relearn->geometry().left()>tabs_->geometry().right()||relearn->geometry().top()>tabs_->geometry().bottom()));
 for(int method:{0,1}){setValue("auto/method",method);applyControls();QApplication::processEvents();auto* wanted=controls_[method?"auto/margin":"auto/threshold"]->parentWidget();auto* other=controls_[method?"auto/threshold":"auto/margin"]->parentWidget();check(QString("Only the relevant AUTO threshold is shown: %1").arg(method),!wanted->isHidden()&&other->isHidden());check(QString("AUTO threshold follows method selector: %1").arg(method),wanted->geometry().left()>controls_["auto/method"]->parentWidget()->geometry().right());}
 setValue("auto/method",2);applyControls();QApplication::processEvents();check("AUTO signal-to-noise method shows only its own threshold",!controls_["auto/snr"]->parentWidget()->isHidden()&&controls_["auto/margin"]->parentWidget()->isHidden()&&controls_["auto/threshold"]->parentWidget()->isHidden()&&controls_["auto/attack"]->parentWidget()->isHidden()&&relearn->isEnabled());
 for(int page:{1,2,3,4,5,6,7}){selectMode(page);QString key=page==7?"auto":page==1?"nr":"nr"+QString::number(page);check("NR frame uses editing function color: "+key,nrFrame->property("renderedFunctionKey").toString()==key&&nrFrame->styleSheet().contains(colors_[key]));}selectMode(7);
 for(auto* frame:findChildren<QFrame*>())if(frame->property("functionKey").isValid()&&!frame->property("nrPanel").toBool()){QString key=frame->property("functionKey").toString();check("Function card border matches palette: "+key,frame->styleSheet().contains(colors_[key]));}
 auto folded=profile();auto collapsed=folded["settings"].toObject();collapsed["ui/collapsed/nr"]=true;collapsed["ui/collapsed/leveler"]=true;folded["settings"]=collapsed;QString foldError;check("Collapsed presentation round-trips through profile",applyProfile(folded,&foldError)&&parameters_->isHidden()&&value("ui/collapsed/leveler").toBool());setValue("ui/collapsed/nr",false);setValue("ui/collapsed/leveler",false);applyControls();selectMode(7);

 check("NR tabs and settings share a rounded card",nrFrame->objectName()=="card"&&nrFrame->property("nrPanel").toBool()&&parameters_->parentWidget()->isAncestorOf(tabs_)&&nrFrame->styleSheet().contains("border-radius:9px"));
 auto* selection=findChild<QWidget*>("autoSelectionRow");auto* detection=findChild<QWidget*>("autoDetectionRow");
 check("AUTO selection is a separate row above detection",selection&&detection&&selection->geometry().bottom()<detection->geometry().top()&&selection->isAncestorOf(controls_["auto/enabled"])&&detection->isAncestorOf(controls_["auto/method"]));
 auto* explanation=findChild<QLabel*>("autoHelp");
 check("AUTO status and explanation have no dead gap",explanation&&explanation->y()-(autoState_->y()+autoState_->height())<=12);
 check("Input/output tap and gain merged into eight stages",chain_->stageCount()==9);
 for(const auto& key:{"nr5/maxGain","nr5/alpha"}){auto* field=qobject_cast<QDoubleSpinBox*>(controls_[key]);auto* editor=field->findChild<QLineEdit*>();check(QString("Numeric field fits text without excessive padding: ")+key,editor&&editor->width()>=editor->fontMetrics().horizontalAdvance(editor->text())+3&&field->width()<=field->fontMetrics().horizontalAdvance("-0000.000")+42);}
 check("Obsolete spectral zoom control removed",!controls_.contains("visual/zoom"));
 for(auto it=controls_.begin();it!=controls_.end();++it)check("Help exists: "+it.key(),!it.value()->toolTip().isEmpty());
 for(auto* field:findChildren<QDoubleSpinBox*>())check("Numeric text is centered: "+field->objectName(),field->alignment()==Qt::AlignCenter);
 check("NR choices do not reserve long-model width",controls_["auto/weak"]->width()<100&&controls_["auto/strong"]->width()<100);
 for(const auto& key:{"auto/weak","auto/strong"}){auto* combo=qobject_cast<QComboBox*>(controls_[key]);QStyleOptionComboBox option;option.initFrom(combo);option.currentText=combo->currentText();option.frame=true;QRect content=combo->style()->subControlRect(QStyle::CC_ComboBox,&option,QStyle::SC_ComboBoxEditField,combo);int longest=0;for(int i=0;i<combo->count();i++)longest=std::max(longest,combo->fontMetrics().horizontalAdvance(combo->itemText(i)));check(QString("NR choice text is not clipped: ")+key,content.width()>=longest+2);}
 setValue("ui/collapsed/agc",false);applyControls();{QEventLoop settle;QTimer::singleShot(80,&settle,&QEventLoop::quit);settle.exec();}
 check("AGC enable is visible in the left header",controls_["agc/enabled"]->isVisible()&&controls_["agc/enabled"]->x()<=5&&controls_["agc/enabled"]->mapTo(findChild<QWidget*>("inputControls"),QPoint()).y()<controls_["audio/bandwidth"]->mapTo(findChild<QWidget*>("inputControls"),QPoint()).y());
 check("AGC Defaults is above the parameter fields",findChild<QPushButton*>("defaults/input")->mapTo(findChild<QWidget*>("inputControls"),QPoint()).y()<controls_["audio/bandwidth"]->mapTo(findChild<QWidget*>("inputControls"),QPoint()).y());
 check("NR defaults share the tab header",findChild<QPushButton*>("defaults/nr")->parentWidget()->isAncestorOf(tabs_));
 for(auto* button:findChildren<QPushButton*>())if(button->objectName().startsWith("defaults/"))check("Defaults help: "+button->objectName(),!button->toolTip().isEmpty());
 for(auto* row:{selection,detection}){QMap<int,QList<int>> centers;for(auto* field:row->findChildren<QDoubleSpinBox*>()){auto* group=field->parentWidget();centers[group->geometry().center().y()]<<field->mapTo(row,field->rect().center()).y();}for(const auto& ys:centers)if(!ys.isEmpty())check("AUTO row fields have a shared vertical center",*std::max_element(ys.begin(),ys.end())-*std::min_element(ys.begin(),ys.end())<=2);}

 for(auto* slider:{gainIn_,gainOut_}){int before=slider->value();QWheelEvent ev(QPointF(slider->rect().center()),QPointF(slider->mapToGlobal(slider->rect().center())),QPoint(),QPoint(0,120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);QApplication::sendEvent(slider,&ev);check("Gain wheel changes exactly one dB",slider->value()==before+1);slider->setValue(before);}
 QString savedError;applyProfile(saved,&savedError);
setValue("nr5/alpha",1.3);setValue("leveler/boost",18);setValue("visual/fft",8192);QString error;
 check("Complete profile reload",applyProfile(saved,&error)&&profile().value("settings")==saved.value("settings")&&profile().value("colors")==saved.value("colors"));
 auto bad=saved;auto fields=bad["settings"].toObject();fields["nr5/alpha"]=100;bad["settings"]=fields;
 check("Reject invalid DSP value without mutation",!applyProfile(bad,&error)&&profile().value("settings")==saved.value("settings"));
 for(const auto& lang:languages()){setLanguage(lang);check("Qt catalog "+lang,!translator_.isEmpty()&&!QIcon(":/flags/"+lang+".svg").pixmap(30,20).isNull()&&(lang=="en_GB"||tx("Settings")!="Settings"));}
 setLanguage("pt_PT");
 std::vector<float> tone(8192);for(int i=0;i<8192;i++)tone[i]=float(0.25*std::sin(2*3.141592653589793*86*i/4096));
 for(int mode=0;mode<6;mode++){
   VisualConfig cfg;cfg.mode=mode;cfg.smoothing=0;
   for(int frame=0;frame<((mode==5||mode==2)?25:1);frame++){scope_->setData(tone,48000,cfg);scopeIn_->setData(tone,48000,cfg);QEventLoop wait;QTimer::singleShot((mode==5||mode==2)?8:60,&wait,&QEventLoop::quit);wait.exec();}
   scope_->grab().save(directory+QString("/Visual_%1.png").arg(mode));scopeIn_->grab().save(directory+QString("/Input_%1.png").arg(mode));
 }
 scope_->setData(tone,48000,VisualConfig{});scopeIn_->setData(tone,48000,VisualConfig{});{QEventLoop wait;QTimer::singleShot(60,&wait,&QEventLoop::quit);wait.exec();}
 for(int visual:{1,2,3,5}){
  VisualConfig exact;exact.mode=visual;exact.maxHz=6000;exact.zoom=8;
  scope_->setData(tone,48000,exact);scopeIn_->setData(tone,48000,exact);{QEventLoop wait;QTimer::singleShot(60,&wait,&QEventLoop::quit);wait.exec();}
  check(QString("Six kHz in EACH monitor, mode %1, regardless of legacy zoom").arg(visual),scope_->frequencyRange()==qMakePair(0.0,6000.0)&&scopeIn_->frequencyRange()==qMakePair(0.0,6000.0));
 }
 {VisualConfig exact;exact.mode=1;exact.maxHz=10000;scope_->setData(tone,16000,exact);scopeIn_->setData(tone,16000,exact);QEventLoop wait;QTimer::singleShot(60,&wait,&QEventLoop::quit);wait.exec();check("Frequency range cannot exceed Nyquist",scope_->frequencyRange()==qMakePair(0.0,8000.0));}
 auto legacyZoom=profile();auto oldFields=legacyZoom["settings"].toObject();oldFields.remove("visual/amplitudeZoom");oldFields["visual/zoom"]=2;oldFields["visual/range"]=6000;oldFields["visual/mode"]=1;legacyZoom["settings"]=oldFields;legacyZoom["version"]="15";QString zoomError;
 check("Legacy zoom profile imports",applyProfile(legacyZoom,&zoomError));updateAudio();{QEventLoop wait;QTimer::singleShot(60,&wait,&QEventLoop::quit);wait.exec();}
 check("Legacy 2x profile preserves six kHz on BOTH monitors",scope_->frequencyRange()==qMakePair(0.0,6000.0)&&scopeIn_->frequencyRange()==qMakePair(0.0,6000.0)&&!profile()["settings"].toObject().contains("visual/zoom"));
 check("Amplitude zoom hidden for spectra",!controls_["visual/amplitudeZoom"]->parentWidget()->isVisible());
 selectMode(7);scope_->setData(tone,48000,VisualConfig{1,4096,0,1,6000});scopeIn_->setData(tone,48000,VisualConfig{1,4096,0,1,6000});{QEventLoop wait;QTimer::singleShot(60,&wait,&QEventLoop::quit);wait.exec();}
 grab().save(directory+"/V23_AUTO_6kHz.png");
 ChainState preview;preview.running=true;preview.stats.activeMode=2;preview.stats.autoConfigured=true;preview.stats.detectorDbfs=-18;preview.stats.agcEnabled=true;preview.stats.agcReady=true;preview.stats.agcPosition=1;preview.stats.bandwidthHz=2900;preview.monoInput=true;preview.leveler=true;chain_->setState(preview);tabs_->setActual(2);
 check("AUTO audible NR2 node has NR2 function color",chain_->stageColor(4)==QColor(colors_["nr2"]));
 double dpi=devicePixelRatioF();
 for(const auto& size:{QSize(1280,720),QSize(1600,900),QSize(1920,1080)}){
   QSize logical(int(size.width()/dpi),int(size.height()/dpi));resize(logical);QApplication::processEvents();
   routesToggle_->setChecked(false);QApplication::processEvents();
   auto root=centralWidget()->rect();auto gainRect=QRect(gainArea_->mapTo(centralWidget(),QPoint()),gainArea_->size());auto startRect=QRect(start_->mapTo(centralWidget(),QPoint()),start_->size());
   check(QString("Header/gains fit %1x%2 at scale %3").arg(size.width()).arg(size.height()).arg(dpi),root.contains(startRect)&&start_->isVisible()&&scopeIn_->rect().contains(gainIn_->geometry())&&scope_->rect().contains(gainOut_->geometry())&&width()<=logical.width()+2&&height()<=logical.height()+2);
   grab().save(directory+QString("/V23_%1x%2_scale%3.png").arg(size.width()).arg(size.height()).arg(dpi));routesToggle_->setChecked(true);
 }
 savedProfileState_=settingsFingerprint();QTimer::singleShot(350,this,[this,directory,&check]{if(auto* dialog=settingsDialog_.data()){auto* navigation=static_cast<SettingsPages*>(dialog->findChild<QWidget*>("settingsTabs"));for(int w:{450,620}){dialog->resize(w,540);QApplication::processEvents();check(QString("Settings navigation fits without scroll buttons at %1 px").arg(w),navigation&&navigation->navigationFits()&&dialog->findChildren<QTabBar*>().isEmpty());dialog->grab().save(directory+QString("/V23_Settings_%1.png").arg(w));}dialog->accept();}});showSettings();{QEventLoop wait;connect(settingsDialog_,&QDialog::finished,&wait,&QEventLoop::quit);QTimer::singleShot(2500,&wait,&QEventLoop::quit);wait.exec();}
 QJsonObject result{{"status",success?"PASS":"FAIL"},{"qt",qVersion()},{"devicePixelRatio",dpi},{"checks",checks}};
 QSaveFile file(directory+"/ui-tests.json");if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(result).toJson());file.commit();}
 return success;
}

bool MainWindow::eventFilter(QObject* object,QEvent* event){
 if(event->type()==QEvent::ContextMenu){auto* w=qobject_cast<QWidget*>(object);QString key;for(auto* a=w;a&&a!=this;a=a->parentWidget())if(controls_.key(a)!=""){key=controls_.key(a);break;}QString section;for(auto* a=w;a&&a!=this;a=a->parentWidget())if(a->property("settingsSection").isValid()){section=a->property("settingsSection").toString();break;}if(key.startsWith("visual/"))section=key=="visual/barStyle"?"visual/bars":key=="visual/fft"||key=="visual/window"?"visual/spectrum":"visual/monitors";else if(key.startsWith("recording/"))section="recording";else if(key=="audio/inputGain"||key=="audio/outputGain")section="appearance/input";else if(key=="ui/latencyWarning")section="diagnostics";
 if(w&&isAncestorOf(w)&&!section.isEmpty()&&!settingsDialog_.isNull()&&settingsDialog_->isAncestorOf(w))section.clear();
 if(w&&isAncestorOf(w)&&!section.isEmpty()){auto* e=static_cast<QContextMenuEvent*>(event);QMenu menu(this);connect(menu.addAction(tx("Abrir Definições desta função…")),&QAction::triggered,this,[this,section]{showSettings(section);});menu.exec(e->globalPos());return true;}}
if(event->type()==QEvent::Wheel){if(auto* slider=qobject_cast<QSlider*>(object)){if(isAncestorOf(slider)&&slider->isEnabled()){auto* wheel=static_cast<QWheelEvent*>(event);int delta=slider->property("wheelDelta").toInt()+wheel->angleDelta().y(),steps=delta/120;slider->setProperty("wheelDelta",delta-steps*120);slider->setValue(slider->value()+steps*slider->singleStep());wheel->accept();return true;}}}if(event->type()==QEvent::ToolTip&&!value("ui/tooltips").toBool()){if(auto* w=qobject_cast<QWidget*>(object))if(w==this||isAncestorOf(w)){QToolTip::hideText();return true;}}return QMainWindow::eventFilter(object,event);}
void MainWindow::resizeEvent(QResizeEvent* e){QMainWindow::resizeEvent(e);if(auto* grip=findChild<QSizeGrip*>("mainResizeGrip")){grip->move(width()-grip->width(),height()-grip->height());grip->raise();}if(parameters_)QTimer::singleShot(0,this,[this]{auto* p=parameters_->currentWidget();if(!p)return;p->layout()->activate();int h=p->layout()->totalHeightForWidth(parameters_->width());if(h<0)h=p->sizeHint().height();parameters_->setFixedHeight(std::max(60,h+4));});if(visualPair_)visualPair_->setOrientation(width()<950?Qt::Vertical:Qt::Horizontal);}

void MainWindow::refreshHelp(){
 for(auto* b:findChildren<QPushButton*>())if(b->objectName().startsWith("defaults/"))b->setToolTip(tx("Restore defaults for this panel. Audio routes are unchanged."));
 if(tabs_)tabs_->setToolTip(tx("AUTO: first click opens its settings; click again while selected to disable. When disabled, click to enable."));
 const auto& descriptions=parameterDescriptions();
 for(auto it=controls_.begin();it!=controls_.end();++it){auto* w=it.value();QString source=descriptions.value(it.key());if(source.isEmpty()&&it.key().startsWith("nr6/"))source=descriptions.value("nr5/"+it.key().mid(4));if(source.isEmpty())continue;QString html="<qt><p style='white-space:normal;max-width:360px;'>"+tx(source).toHtmlEscaped()+"</p>";
  auto interval=[&](double low,double high,double step,int decimals){return "<p><b>"+tx("Minimum").toHtmlEscaped()+":</b> "+w->locale().toString(low,'f',decimals)+" &nbsp; <b>"+tx("Maximum").toHtmlEscaped()+":</b> "+w->locale().toString(high,'f',decimals)+"<br/><b>"+tx("Step").toHtmlEscaped()+":</b> "+w->locale().toString(step,'f',decimals)+"</p>";};
  if(auto* n=qobject_cast<QDoubleSpinBox*>(w))html+=interval(n->minimum(),n->maximum(),n->singleStep(),n->decimals());
  else if(auto* slider=qobject_cast<QSlider*>(w))html+=interval(slider->minimum(),slider->maximum(),slider->singleStep(),0);
  else if(auto* combo=qobject_cast<QComboBox*>(w)){if(!combo->property("device").toBool()){QStringList options;for(int i=0;i<combo->count();i++)options<<combo->itemText(i).toHtmlEscaped();html+="<p><b>"+tx("Options")+":</b> "+options.join(" · ")+"</p>";bool numeric=true;double low=1e99,high=-1e99;for(int i=0;i<combo->count();i++){bool ok=false;double x=combo->itemData(i).toDouble(&ok);numeric&=ok;low=std::min(low,x);high=std::max(high,x);}if(numeric&&combo->count())html+="<p><b>"+tx("Minimum")+":</b> "+QString::number(low)+" · <b>"+tx("Maximum")+":</b> "+QString::number(high)+"</p>";}}
  else if(qobject_cast<QCheckBox*>(w))html+="<p>0: "+tx("Disabled")+" · 1: "+tx("Enabled")+"</p>";
  w->setToolTip(html+"</qt>");
 }
}

QByteArray MainWindow::settingsFingerprint()const{auto p=profile();return QJsonDocument(QJsonObject{{"settings",p["settings"]},{"colors",p["colors"]},{"language",p["language"]},{"filterMode",p["filterMode"]},{"autoSuspended",p["autoSuspended"]}}).toJson(QJsonDocument::Compact);}
QString MainWindow::recordingDirectory()const{QString folder=value("recording/folder").toString().trimmed().replace('\\','/');if(folder.isEmpty()||QDir::isAbsolutePath(folder)||folder.split('/').contains(".."))folder="Gravacoes";return QDir(QCoreApplication::applicationDirPath()).filePath(folder);}
void MainWindow::toggleRecording(){
 auto& r=audio_->recorder();if(r.active()){r.stop();updateRecording();return;}if(!audio_->running()){
  if(!recordArmed_){QString base=recordingDirectory();while(!base.isEmpty()&&!QDir(base).exists())base=QFileInfo(base).path();QStorageInfo disk(base);const double freeMB=disk.bytesAvailable()/1048576.,needMB=std::max(value("recording/freeMB").toDouble(),disk.bytesTotal()/1048576.*value("recording/freePercent").toDouble()/100);
   if(disk.isValid()&&freeMB<needMB){recordingWarning(tx("Não há espaço livre suficiente para gravar.\n\nLivre: %1 MB · reserva pedida: %2 MB.\nLiberta espaço ou baixa a reserva em Definições → Gravação.").arg(freeMB,0,'f',0).arg(needMB,0,'f',0));return;}}
  recordArmed_=!recordArmed_;status_->setText(recordArmed_?tx("Gravação preparada: começa ao carregar em Iniciar áudio."):tx("Gravação cancelada."));updateRecording();return;}recordArmed_=false;auto now=QDateTime::currentDateTime();QString directory=recordingDayDirectory(recordingDirectory(),now),stamp=now.toString("yyyy-MM-dd_HH-mm-ss-zzz");
 RecordingOptions options;options.format=value("recording/format").toInt();options.bitrate=value("recording/bitrate").toInt();options.paired=value("recording/taps").toInt()==4;options.syncSeparate=value("recording/sync").toBool()&&value("recording/taps").toInt()==3;int preset=value("recording/timePreset").toInt();options.maxSeconds=preset<0?60*value("recording/maxMinutes").toDouble():preset;options.minFreePercent=value("recording/freePercent").toDouble();options.minFreeBytes=uint64_t(value("recording/freeMB").toDouble()*1024*1024);options.encoderDirectory=std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString());
 if(!r.start(std::filesystem::path(directory.toStdWString()),stamp.toStdString(),options.paired?3:value("recording/taps").toInt(),audio_->sampleRate(),value("recording/bits").toInt(),value("recording/channels").toInt(),options)){const QString why=r.fault()==5?tx("Espaço livre no disco abaixo da reserva configurada."):r.fault()==6?tx("O codificador (FLAC.dll ou NRMP3.dll) não arrancou. Experimenta o formato WAV."):tx("Não foi possível criar o ficheiro em:\n%1").arg(QDir::toNativeSeparators(directory));status_->setText(tx("Gravação não iniciada. ")+why);recordingWarning(tx("A gravação não começou.\n\n")+why);}else status_->setText("A gravar em "+QDir::toNativeSeparators(directory));updateRecording();
}
void MainWindow::recordingWarning(const QString& text){
 // Not modal: the audio and the meters keep running while the warning is open.
 auto* box=new QMessageBox(QMessageBox::Warning,tx("Gravação"),text,QMessageBox::Ok,this);box->setAttribute(Qt::WA_DeleteOnClose);box->show();
}
void MainWindow::updateRecording(){
 if(!record_)return;auto& r=audio_->recorder();if(r.active()&&r.fault()){int fault=r.fault();r.stop();status_->setText(fault==4?tx("Gravação finalizada: duração máxima atingida."):fault==5?tx("Gravação finalizada: reserva mínima de espaço em disco."):fault==2?tx("Gravação interrompida: fila cheia; o disco/codificador não acompanhou o áudio."):fault==3?tx("Gravação finalizada no limite WAV de 4 GiB."):tx("Erro ao codificar ou escrever a gravação."));if(fault!=4)recordingWarning(tx("A gravação parou antes do tempo.\n\n")+status_->text()+tx("\n\nO que já foi gravado ficou guardado."));}
 if(r.active()&&!recordingWasActive_)recordingBlink_.start();recordingWasActive_=r.active();record_->setEnabled(true);recordPause_->setEnabled(r.active());recordStop_->setEnabled(r.active());recordPause_->setText(r.paused()?tx("Continuar"):tx("Pausa"));recordPause_->setStyleSheet(r.active()&&r.paused()&&(!recordingBlink_.isValid()||(recordingBlink_.elapsed()/1000)%2==0)?"QToolButton{background:#cc8a15;color:#111111;border:2px solid #ffca52;}":"");bool red=r.active()&&!r.paused()&&(!recordingBlink_.isValid()||(recordingBlink_.elapsed()/1000)%2==0);record_->setStyleSheet(red?"QToolButton{background:#ba232b;color:white;border:2px solid #ff5151;}":r.active()||recordArmed_?"QToolButton{border:2px solid #ff5151;}":"");record_->setText(recordArmed_&&!r.active()?"REC ⏳":"REC");
 uint64_t frames=std::max(r.frames(0),r.frames(1));int seconds=int(frames/std::max(1,r.sampleRate()));recordStop_->setText(QString("Stop %1:%2:%3").arg(seconds/3600,2,10,QChar('0')).arg((seconds/60)%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0')));
 for(auto it=controls_.begin();it!=controls_.end();++it)if(it.key().startsWith("recording/"))it.value()->setEnabled(!r.active());if(!r.active()){controls_["recording/bitrate"]->setEnabled(value("recording/format").toInt()==2);controls_["recording/bits"]->setEnabled(value("recording/format").toInt()!=2);controls_["recording/channels"]->setEnabled(value("recording/taps").toInt()!=4);controls_["recording/sync"]->setEnabled(value("recording/taps").toInt()>=3);controls_["recording/maxMinutes"]->setEnabled(value("recording/timePreset").toInt()<0);}
}

// V2.7.15: panels chosen in Definições → Geral. Hiding a panel does not turn its function off.
void MainWindow::applyPanelVisibility(){
 for(auto* frame:findChildren<QFrame*>()){const QVariant panel=frame->property("panelKey");if(!panel.isValid())continue;const QString key="ui/panel/"+panel.toString();if(controls_.contains(key))frame->setVisible(value(key).toBool());}
 // NR filter tabs (0 OFF, 1 AUTO, 2 NR, 3 NR2+, 4 NR3, 5 NR4, 6 NR5, 7 NR5+). OFF and the tab in use always stay.
 if(tabs_){const char* keys[]={nullptr,"auto","nr","nr2","nr3","nr4","nr5","nr6"};for(int i=1;i<tabs_->count()&&i<8;i++){const QString key=QString("ui/nrtab/")+keys[i];if(!controls_.contains(key))continue;tabs_->setTabVisible(i,value(key).toBool()||i==tabs_->currentIndex()||i==tabs_->actual());}}
}
// Small file next to session.json for things that are not settings (last update check, shortcut).
void MainWindow::loadAppState(){QFile file(configDir_+"/app_state.json");if(file.open(QIODevice::ReadOnly)){const auto doc=QJsonDocument::fromJson(file.readAll());if(doc.isObject())appState_=doc.object();}}
void MainWindow::saveAppState(){QSaveFile file(configDir_+"/app_state.json");if(file.open(QIODevice::WriteOnly)){file.write(QJsonDocument(appState_).toJson(QJsonDocument::Indented));file.commit();}}
void MainWindow::startServices(){
 loadAppState();updateVersionLabel();
 QTimer::singleShot(1500,this,[this]{checkDesktopShortcut();});
 QTimer::singleShot(4000,this,[this]{checkForUpdate(false,true);}); // every start, even on the same day
 auto* daily=new QTimer(this);daily->setInterval(60*60*1000);connect(daily,&QTimer::timeout,this,[this]{checkForUpdate(false);});daily->start();
}
void MainWindow::updateVersionLabel(){
 if(!version_)return;const QString tag=appState_.value("updateLatestTag").toString(),url=appState_.value("updateLatestUrl").toString();
 if(value("update/check").toBool()&&releaseNewer(tag,nrVersion())&&url.startsWith("https://github.com/")){
  version_->setText(QString("<a href=\"%1\" style=\"color:#ff3b3b;text-decoration:none;font-weight:700;\">%2 → %3</a>").arg(url.toHtmlEscaped(),QString(nrVersion()),tag.toHtmlEscaped()));
  version_->setToolTip(tx("Versão nova no GitHub: %1. Clica para abrir a página da versão.").arg(tag));version_->setCursor(Qt::PointingHandCursor);
 }else{version_->setText(QString("<span style=\"color:#8a8a8a;\">%1</span>").arg(nrVersion()));version_->setToolTip({});version_->unsetCursor();}
}
void MainWindow::checkForUpdate(bool manual,bool atStart){
 if(!manual){if(!value("update/check").toBool())return;if(!atStart){if(!value("update/check").toBool())return;const auto last=QDateTime::fromString(appState_.value("updateLastCheck").toString(),Qt::ISODate);if(last.isValid()&&last.secsTo(QDateTime::currentDateTimeUtc())<23*3600)return;}}
 if(!net_)net_=new QNetworkAccessManager(this);
 QNetworkRequest request(QUrl("https://api.github.com/repos/CT2FRQ/Ham-DSP-Studio/releases?per_page=30"));
 request.setHeader(QNetworkRequest::UserAgentHeader,QString("HamDSPStudio/")+nrVersion());request.setRawHeader("Accept","application/vnd.github+json");request.setTransferTimeout(20000);
 if(manual)status_->setText(tx("A procurar versões novas no GitHub…"));
 auto* reply=net_->get(request);
 connect(reply,&QNetworkReply::finished,this,[this,reply,manual]{
  reply->deleteLater();
  if(reply->error()!=QNetworkReply::NoError){if(manual)status_->setText(tx("Não foi possível ver as versões no GitHub: %1").arg(reply->errorString()));return;}
  const ReleaseInfo best=newestRelease(reply->readAll());
  appState_["updateLastCheck"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
  if(!best.tag.isEmpty()){appState_["updateLatestTag"]=best.tag;appState_["updateLatestUrl"]=best.url;}
  saveAppState();updateVersionLabel();
  if(manual)status_->setText(releaseNewer(best.tag,nrVersion())?tx("Há uma versão nova: %1. Clica na versão, no topo da janela, para abrir a página.").arg(best.tag):tx("Tens a versão mais recente (%1).").arg(nrVersion()));
 });
}
// V2.7.15: once per program folder, offer a desktop shortcut (or to point the old one at this version).
void MainWindow::checkDesktopShortcut(){
#ifdef Q_OS_WIN
 const QString exe=QDir::toNativeSeparators(QCoreApplication::applicationFilePath()),dir=QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
 if(appState_.value("shortcutCheckedDir").toString().compare(dir,Qt::CaseInsensitive)==0)return;
 const QString desktop=QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);if(desktop.isEmpty()||!QDir(desktop).exists())return;
 QString ours,older,olderTarget;
 for(const auto& info:QDir(desktop).entryInfoList({"*.lnk"},QDir::Files)){
  const QString target=QDir::toNativeSeparators(info.symLinkTarget());if(target.isEmpty())continue;const QString name=QFileInfo(target).fileName();
  if(name.compare("HamDSPStudio.exe",Qt::CaseInsensitive)!=0&&name.compare("NRDSPStudio.exe",Qt::CaseInsensitive)!=0)continue;
  if(target.compare(exe,Qt::CaseInsensitive)==0){ours=info.absoluteFilePath();break;}
  if(older.isEmpty()){older=info.absoluteFilePath();olderTarget=target;}
 }
 appState_["shortcutCheckedDir"]=dir;saveAppState(); // ask only once for each folder
 if(!ours.isEmpty())return;
 const bool update=!older.isEmpty();const QString linkPath=update?older:desktop+"/Ham DSP Studio.lnk";
 const QString question=update?tx("O atalho no ambiente de trabalho abre o Ham DSP Studio noutra pasta:\n%1\n\nQueres que passe a abrir esta versão?\n%2").arg(olderTarget,exe):tx("Não há atalho do Ham DSP Studio no ambiente de trabalho. Queres criar um para esta versão?\n%1").arg(exe);
 auto* box=new QMessageBox(QMessageBox::Question,"Ham DSP Studio",question,QMessageBox::Yes|QMessageBox::No,this);box->setObjectName("desktopShortcut");box->setAttribute(Qt::WA_DeleteOnClose);
 box->button(QMessageBox::Yes)->setText(update?tx("Atualizar atalho"):tx("Criar atalho"));box->button(QMessageBox::No)->setText(tx("Agora não"));
 connect(box,&QMessageBox::finished,this,[this,linkPath](int answer){
  if(answer!=QMessageBox::Yes)return;if(QFile::exists(linkPath))QFile::remove(linkPath);
  status_->setText(QFile::link(QCoreApplication::applicationFilePath(),linkPath)?tx("Atalho no ambiente de trabalho pronto."):tx("Não foi possível criar o atalho no ambiente de trabalho."));});
 box->open();
#endif
}
