#pragma once
#include <QTabBar>
#include <QMouseEvent>
#include <QKeyEvent>
#include <QMap>
#include <QPainter>
#include <QPainterPath>
#include <QHelpEvent>
#include <QToolTip>
#include <QCoreApplication>
#include "audioengine.h"
inline QString chainText(const char* s){return QCoreApplication::translate("MainWindow",s);}
class NrTabBar final:public QTabBar {
 QMap<QString,QString> colors_;bool automatic_=false;
 bool selectedBeforeClick_=false;
 int actual_=0;QColor active_="#ff7900",activeText_="#111111",panel_="#1a1a1e",text_="#eeeeee",border_="#44444d";
public:
 using QTabBar::QTabBar;
 void setFunctionColors(const QMap<QString,QString>& c){colors_=c;update();}
 void setAutoState(bool a){automatic_=a;update();}
 void setActual(int i){if(actual_!=i){actual_=i;update();}}
 int actual()const{return actual_;}
 bool clickedSelectedTab()const{return selectedBeforeClick_;}
 void setColors(QColor a,QColor at,QColor p,QColor t,QColor b){active_=a;activeText_=at;panel_=p;text_=t;border_=b;update();}
protected:
 void mousePressEvent(QMouseEvent* e)override{selectedBeforeClick_=tabAt(e->position().toPoint())==currentIndex();QTabBar::mousePressEvent(e);}
 void mouseDoubleClickEvent(QMouseEvent* e)override{int i=tabAt(e->position().toPoint());if(e->button()==Qt::LeftButton&&i>=0){selectedBeforeClick_=i==currentIndex();emit tabBarClicked(i);e->accept();return;}QTabBar::mouseDoubleClickEvent(e);}
 void keyPressEvent(QKeyEvent* e)override{if(e->key()==Qt::Key_Space||e->key()==Qt::Key_Return){selectedBeforeClick_=true;emit tabBarClicked(currentIndex());e->accept();return;}QTabBar::keyPressEvent(e);}
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.setRenderHint(QPainter::Antialiasing);for(int i=0;i<count();i++){if(!isTabVisible(i))continue;QRectF r=tabRect(i).adjusted(1,1,-3,-2);QColor function=colors_.value(tabText(i).toLower(),active_.name());bool lit=i==actual_||(i==1&&automatic_);QColor ink=function.lightnessF()>0.55?QColor("#111111"):QColor("#ffffff");p.setPen(QPen(lit?function:border_,1));p.setBrush(lit?function:panel_);p.drawRoundedRect(r,5,5);p.setPen(lit?ink:function);QFont f=font();f.setBold(lit);p.setFont(f);p.drawText(r,Qt::AlignCenter,tabText(i));if(i==currentIndex()&&i!=actual_){p.setPen(QPen(function,2));p.drawLine(r.bottomLeft()+QPointF(6,-2),r.bottomRight()+QPointF(-6,-2));}}}
};
struct ChainState {AudioStats stats;bool running=false,monoInput=false,monoOutput=false,leveler=false;double inputGain=0,outputGain=0;int weak=5,strong=2;};
class ChainWidget final:public QWidget {
 QMap<QString,QString> colors_;ChainState state_;QColor panel_="#1a1a1e",text_="#eeeeee";QList<QRectF> nodes_;QStringList tips_;
 int columns(int width)const{int maximum=std::clamp((width-8)/99,1,9);int rows=(9+maximum-1)/maximum;return (9+rows-1)/rows;}
public:
 explicit ChainWidget(QWidget* parent=nullptr):QWidget(parent){setObjectName("audioChain");setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);setMouseTracking(true);}
 bool hasHeightForWidth()const override{return true;}
 int heightForWidth(int width)const override{return ((9+columns(width)-1)/columns(width))*66+10;}
 QSize sizeHint()const override{return QSize(990,heightForWidth(width()>10?width():990));}
 QSize minimumSizeHint()const override{return QSize(240,76);}
 int stageCount()const{return 9;}
 QColor stageColor(int i)const{QString nr=state_.stats.activeMode==1?"nr":"nr"+QString::number(state_.stats.activeMode);QString key=i==0?"inputGain":i==8?"outputGain":i==3||i==5?"agc":(i==6||i==7)?"leveler":i==4?nr:"border";return QColor(colors_.value(key,"#35c875"));}
 void setFunctionColors(const QMap<QString,QString>& c){colors_=c;update();}
 void setState(const ChainState& s){state_=s;update();}
 void setColors(QColor panel,QColor text){panel_=panel;text_=text;update();}
protected:
 void resizeEvent(QResizeEvent*)override{setMinimumHeight(heightForWidth(width()));updateGeometry();}
 bool event(QEvent* e)override{if(e->type()==QEvent::ToolTip){auto* h=static_cast<QHelpEvent*>(e);for(int i=0;i<nodes_.size();i++)if(nodes_[i].contains(h->pos())){QToolTip::showText(h->globalPos(),tips_.value(i),this);return true;}QToolTip::hideText();return true;}return QWidget::event(e);}
 void paintEvent(QPaintEvent*)override{
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);int cols=columns(width());double cell=(width()-8.0)/cols,nodeW=std::min(120.0,cell-13);nodes_.clear();tips_.clear();
  const auto& a=state_;auto s=a.stats;QString nr=s.activeMode==0?"BYPASS":DspBackend::name(static_cast<DspBackend::Mode>(s.activeMode));
  QStringList labels={chainText("Tap A - Input gain"),chainText("Mono input"),"AF",chainText("AGC before NR"),nr,chainText("AGC after NR"),"RX Leveler",chainText("Soft output gate"),chainText("Tap B - Output gain")};
  QStringList detail={QString::number(a.inputGain,'f',0)+" dB",a.monoInput?"MONO":"STEREO",s.bandwidthHz>0?QString::number(s.bandwidthHz/1000,'f',1)+" kHz":"OFF",s.agcEnabled&&s.agcPosition==1?"ON":(s.agcReady?"Standby":"OFF"),s.autoConfigured?(s.autoSuspended?"AUTO - pause":QString("AUTO - %1 dBFS").arg(s.detectorDbfs,0,'f',0)):chainText("Manual"),s.agcEnabled&&s.agcPosition==0?"ON":(s.agcReady?"Standby":"OFF"),a.leveler?QString::number(s.levelerGainDb,'f',1)+" dB":"OFF",s.gateEnabled?QString::number(s.gateGainDb,'f',1)+" dB":"OFF",QString::number(a.outputGain,'f',0)+" dB"+(a.monoOutput?" - M":" - S")};
  bool on[]={true,a.monoInput,s.bandwidthHz>0,s.agcEnabled&&s.agcPosition==1,s.activeMode!=0,s.agcEnabled&&s.agcPosition==0,a.leveler,s.gateEnabled,true};
  for(int i=0;i<9;i++){int row=i/cols,col=i%cols;if(row%2)col=cols-1-col;nodes_.append(QRectF(4+col*cell+(cell-nodeW)/2,6+row*66,nodeW,49));tips_<<labels[i]+"\n"+detail[i];}
  for(int i=0;i<8;i++){QRectF l=nodes_[i],r=nodes_[i+1];QPointF start,end;QPainterPath line;bool down=i/cols!=(i+1)/cols;
   if(down){start=QPointF(l.center().x(),l.bottom());end=QPointF(r.center().x(),r.top());line.moveTo(start);line.lineTo(end);}else{bool right=r.x()>l.x();start=QPointF(right?l.right():l.left(),l.center().y());end=QPointF(right?r.left():r.right(),r.center().y());line.moveTo(start);line.lineTo(end);}
   QColor c=a.running?QColor("#35c875"):QColor("#62666b");p.setPen(QPen(c,1.7));p.drawPath(line);QPointF u=end-start;double length=std::hypot(u.x(),u.y());if(length>0){u/=length;QPointF n(-u.y(),u.x());p.setBrush(c);p.drawPolygon(QPolygonF{end,end-u*6+n*3,end-u*6-n*3});}}
  for(int i=0;i<9;i++){bool active=a.running&&on[i];QString key=i==0?"inputGain":i==8?"outputGain":i==3||i==5?"agc":(i==6||i==7)?"leveler":i==4?(nr.toLower()):"border";QColor function=stageColor(i);QColor border=active?function:QColor("#62666b");p.setPen(QPen(border,active?1.6:1));p.setBrush(active?function.darker(330):panel_);p.drawRoundedRect(nodes_[i],6,6);p.setPen(active?QColor("#ffffff"):text_);QFont f=font();f.setPixelSize(11);f.setBold(true);p.setFont(f);p.drawText(nodes_[i].adjusted(3,4,-3,-22),Qt::AlignCenter|Qt::TextWordWrap,labels[i]);f.setBold(false);f.setPixelSize(10);p.setFont(f);p.drawText(nodes_[i].adjusted(2,24,-2,-3),Qt::AlignCenter,detail[i]);}
 }
};
