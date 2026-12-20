#include <QCoreApplication>
#include "scopewidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QMetaObject>
#include <chrono>
#include <QWheelEvent>
#include <QMouseEvent>
#include <cstring>
#include <QMenu>
#include <QContextMenuEvent>
#include <QResizeEvent>
#include <QTimer>
#include <functional>
class VuResizeGrip final:public QWidget {
 bool dragging_=false;QPoint start_;std::function<void(QPoint)> moved_;
public:VuResizeGrip(QWidget* parent,std::function<void(QPoint)> moved):QWidget(parent),moved_(std::move(moved)){setObjectName("vuResizeGrip");setFixedSize(26,26);setCursor(Qt::SizeFDiagCursor);setToolTip(QCoreApplication::translate("MainWindow","Arrastar para redimensionar a visualização. O VU mantém a proporção 16:9."));}
protected:void paintEvent(QPaintEvent*)override{QPainter p(this);p.setPen(QColor("#a0a0a0"));for(int i:{6,12,18})p.drawLine(width()-i,height()-3,width()-3,height()-i);}
void mousePressEvent(QMouseEvent* e)override{if(e->button()==Qt::LeftButton){dragging_=true;start_=e->globalPosition().toPoint();setProperty("startHeight",parentWidget()->height());setProperty("startWidth",parentWidget()->width());grabMouse();e->accept();}}
void mouseMoveEvent(QMouseEvent* e)override{if(dragging_){moved_(e->globalPosition().toPoint()-start_);e->accept();}}
void mouseReleaseEvent(QMouseEvent* e)override{dragging_=false;releaseMouse();e->accept();}
};
ScopeWidget::ScopeWidget(QWidget* p):QWidget(p),worker_([this]{work();}){
 visualClock_.start();setMinimumHeight(135);setFixedHeight(190);setMinimumWidth(240);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
 gainSlider_=new QSlider(Qt::Vertical,this);gainSlider_->setRange(-36,18);gainSlider_->setPageStep(3);gainSlider_->setSingleStep(1);gainSlider_->setToolTip(QCoreApplication::translate("MainWindow","Ganho manual (dB). Roda: 1 dB; teclado ou arrastar."));
 gainLabel_=new QLabel(this);gainLabel_->setObjectName("gainReadout");gainLabel_->setAlignment(Qt::AlignCenter);
 connect(gainSlider_,&QSlider::valueChanged,this,[this](int n){gainLabel_->setText(QString::number(n)+" dB");});gainLabel_->setText("0 dB");
 peakButton_=new QToolButton(this);peakButton_->setText("Peak");peakButton_->setCheckable(true);peakButton_->setFixedSize(66,22);peakButton_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);peakButton_->setIconSize(QSize(10,10));peakButton_->setToolTip(QCoreApplication::translate("MainWindow","Manter os máximos neste monitor. Desativar para reiniciar."));
 connect(peakButton_,&QToolButton::toggled,this,[this]{syncControls();});
 peakButton_->setStyleSheet("QToolButton{padding:1px 4px;}QToolButton:checked{background:#168be8;color:white;border:1px solid #66bdff;}");
 resizeGrip_=new VuResizeGrip(this,[this](QPoint delta){emit visualHeightChanged(std::clamp(resizeGrip_->property("startHeight").toInt()+(std::abs(delta.x())>std::abs(delta.y())*16/9?int(std::round(delta.x()*9/16.)):delta.y()),135,500));emit visualWidthChanged(std::max(240,resizeGrip_->property("startWidth").toInt()+delta.x()));});resizeGrip_->hide();
 motion_=new QTimer(this);motionClock_.start();connect(motion_,&QTimer::timeout,this,[this]{double dt=std::clamp(motionClock_.restart()/1000.0,.001,.05);double target=std::clamp((meterDb_+60)/60.,0.,1.);for(int i=0;i<3;i++){double h=dt/3;needleSpeed_+=(196*(target-needle_)-25.2*needleSpeed_)*h;needle_=std::clamp(needle_+needleSpeed_*h,0.,1.);}if(config_.mode==6||config_.mode==7)update();});motion_->start(16);

}
ScopeWidget::~ScopeWidget(){{std::lock_guard<std::mutex> lock(mutex_);stop_=true;}cv_.notify_one();worker_.join();}
void ScopeWidget::setTheme(const QColor& s,const QColor& p,const QColor& t,const QColor& spec){signal_=s;panel_=p;text_=t;spectrum_=spec.isValid()?spec:s;gainLabel_->setStyleSheet("color:"+t.name()+";background:transparent;");recolor();update();}
void ScopeWidget::syncControls(){
 gainLabel_->setText(QString::number(gainSlider_->value())+" dB");
 if(peakIconChecked_!=peakButton_->isChecked()){peakIconChecked_=peakButton_->isChecked();peakButton_->setIcon(peakIconChecked_?QIcon(":/icons/check.svg"):QIcon());}
}
void ScopeWidget::setGainColor(const QColor& c){gainSlider_->setStyleSheet("QSlider::groove:vertical{background:#40434a;width:5px;border-radius:2px;}QSlider::add-page:vertical{background:"+c.name()+";}QSlider::handle:vertical{height:18px;margin:0 -9px;background:"+c.name()+";border:1px solid #ddd;border-radius:4px;}");}
void ScopeWidget::setWaterColors(const QColor& low,const QColor& high){if(low==waterLow_&&high==waterHigh_)return;waterLow_=low;waterHigh_=high;recolor();update();}
void ScopeWidget::resizeEvent(QResizeEvent* e){QWidget::resizeEvent(e);gainSlider_->setGeometry(outputSide_?width()-64:40,27,24,std::max(50,height()-54));gainLabel_->setGeometry(outputSide_?width()-77:3,height()-29,72,20);peakButton_->move(width()-76,5);resizeGrip_->move(width()-28,height()-28);}
void ScopeWidget::setSamples(const std::array<float,256>& s){setData(std::vector<float>(s.begin(),s.end()),rate_,config_);}
void ScopeWidget::setData(std::vector<float> s,int rate,const VisualConfig& c){
 bool paletteChanged=config_.palette!=c.palette;if(config_.mode!=c.mode||config_.zoom!=c.zoom||config_.maxHz!=c.maxHz||config_.signalId!=c.signalId){mouseZoom_=1;pan_=0;barRangeReady_=false;waterfall_=QImage();}config_=c;if(paletteChanged)recolor();
 const bool peakMode=c.mode==1||c.mode==2||c.mode==3;peakButton_->setVisible(peakMode);
 resizeGrip_->show();resizeGrip_->raise();
 syncControls();
 {std::lock_guard<std::mutex> lock(mutex_);pending_=std::move(s);pendingRate_=rate;pendingConfig_=c;ready_=true;}cv_.notify_one();
}
void ScopeWidget::work(){
 std::vector<float> smooth,hold;int previousN=0,previousWindow=-1,previousRate=0,previousSignal=-1;
 while(true){
   std::vector<float> samples;VisualConfig config;int rate;
   {std::unique_lock<std::mutex> lock(mutex_);cv_.wait(lock,[this]{return ready_||stop_;});if(stop_)return;samples=std::move(pending_);config=pendingConfig_;rate=pendingRate_;ready_=false;}
   auto start=std::chrono::steady_clock::now();SpectrumFrame fft;fft.rate=rate;fft.n=config.fft;if(config.mode==1||config.mode==2||config.mode==3||config.mode==5)fft=computeSpectrum(samples,rate,config.fft,config.window);
   if(previousN!=fft.n||previousWindow!=config.window||previousRate!=rate||previousSignal!=config.signalId||smooth.size()!=fft.db.size()){smooth=fft.db;hold=fft.db;previousN=fft.n;previousWindow=config.window;previousRate=rate;previousSignal=config.signalId;}
   for(size_t k=0;k<fft.db.size();k++){smooth[k]=static_cast<float>(config.smoothing*smooth[k]+(1-config.smoothing)*fft.db[k]);hold[k]=config.peakHold?std::max(hold[k],smooth[k]):smooth[k];}
   double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
   bool post=false;{std::lock_guard<std::mutex> lock(mutex_);if(stop_)return;latestResult_=Result{std::move(samples),smooth,hold,fft.rate,fft.n,ms,config};computedFrames_.fetch_add(1);if(!deliveryQueued_){deliveryQueued_=true;post=true;}}
   if(post)QMetaObject::invokeMethod(this,[this]{deliver();},Qt::QueuedConnection);
 }
}
void ScopeWidget::deliver(){
 std::optional<Result> result;{std::lock_guard<std::mutex> lock(mutex_);result=std::move(latestResult_);latestResult_.reset();deliveryQueued_=false;}if(!result)return;
 const auto& config=result->config;if(config.signalId!=config_.signalId||config.fft!=config_.fft||config.window!=config_.window||config.mode!=config_.mode)return;
 samples_=std::move(result->samples);db_=std::move(result->db);peaks_=std::move(result->peaks);rate_=result->rate;n_=result->n;computeMs_=result->ms;
      const auto now=visualClock_.elapsed();if(lastFrameMs_)rowPeriodMs_=0.9*rowPeriodMs_+0.1*std::clamp(double(now-lastFrameMs_),1.0,1000.0);lastFrameMs_=now;
      if(config_.mode==3&&config_.barAuto&&!db_.empty()){
        std::vector<float> levels;for(size_t k=1;k<db_.size()&&double(k)*rate_/n_<=limitHz();k++)if(std::isfinite(db_[k]))levels.push_back(db_[k]);
        if(!levels.empty()){std::sort(levels.begin(),levels.end());double lo=std::max(config_.floor,double(levels[levels.size()/10])),hi=std::min(config_.ceiling,double(levels[levels.size()-1]));hi=std::max(lo+12.,hi);double alpha=1-std::exp(-rowPeriodMs_/700.);if(!barRangeReady_){barFloor_=lo;barCeiling_=hi;barRangeReady_=true;}else{barFloor_+=alpha*(lo-barFloor_);barCeiling_+=alpha*(hi-barCeiling_);}}
      }
      if((config_.mode==5||config_.mode==2)&&!db_.empty()){
        if(config_.waterAuto){std::vector<float> sorted;for(size_t k=0;k<db_.size();k++){double hz=double(k)*rate_/n_;if(hz>=firstHz()&&hz<=firstHz()+spanHz())sorted.push_back(db_[k]);}if(!sorted.empty()){std::sort(sorted.begin(),sorted.end());double low=sorted[sorted.size()/10]-5,high=std::max(low+20.0,double(sorted[sorted.size()*98/100])+5);waterFloor_=0.95*waterFloor_+0.05*low;waterCeiling_=0.95*waterCeiling_+0.05*high;}}else{waterFloor_=config_.waterFloor;waterCeiling_=std::max(config_.waterFloor+1,config_.waterCeiling);}
        if(waterfall_.isNull()){waterfall_=QImage(512,128,QImage::Format_Indexed8);recolor();waterfall_.fill(0);}
        const double period=1000./std::clamp(config_.waterSpeed,1.,40.);if(!waterLastMs_)waterLastMs_=now-int(period);waterAccumulator_+=std::clamp(double(now-waterLastMs_),0.,1000.);waterLastMs_=now;int rows=std::min(128,int(waterAccumulator_/period));waterAccumulator_-=rows*period;
        if(rows>0){waterfall_.detach();if(rows<waterfall_.height())std::memmove(waterfall_.scanLine(rows),waterfall_.constScanLine(0),size_t(waterfall_.bytesPerLine())*(waterfall_.height()-rows));
        for(int x=0;x<waterfall_.width();x++){int bin=std::clamp(int((firstHz()+spanHz()*x/(waterfall_.width()-1))*n_/rate_),0,int(db_.size())-1);double v=std::clamp((db_[bin]-waterFloor_)/std::max(1.,waterCeiling_-waterFloor_),0.,1.);waterfall_.scanLine(0)[x]=uchar(std::round(v*255));}
        for(int row=1;row<rows;row++)std::memcpy(waterfall_.scanLine(row),waterfall_.constScanLine(0),waterfall_.bytesPerLine());}rowPeriodMs_=period;

      }
      update();
}

void ScopeWidget::paintEvent(QPaintEvent*){
 QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setBrush(panel_);p.setPen(panel_.lighter(170));p.drawRoundedRect(rect().adjusted(1,1,-1,-1),9,9);
 // The left rail contains only the manual fader, its dB scale and value.
 QRectF plot=outputSide_?QRectF(rect()).adjusted(48,31,-93,-27):QRectF(rect()).adjusted(93,31,-15,-27);if(plot.width()<10||plot.height()<10)return;
 p.setFont(QFont("Segoe UI",8));p.setPen(text_);
 const double top=gainSlider_->y()+9,bottom=gainSlider_->y()+gainSlider_->height()-9,course=std::max(1.,bottom-top);
 const int lineHeight=p.fontMetrics().height()+3,maxLabels=std::max(3,int(course/lineHeight)+1),step=6*int(std::ceil(54.0/(6*(maxLabels-1))));
 const double labelX=outputSide_?width()-34:1;const auto labelAlignment=(outputSide_?Qt::AlignLeft:Qt::AlignRight)|Qt::AlignVCenter;
 for(int tick=18;tick>=-36;tick-=step){double y=top+(18-tick)/54.0*course;if(tick!=18&&tick!=-36&&bottom-y<lineHeight)continue;p.drawText(QRectF(labelX,y-lineHeight/2.,32,lineHeight),labelAlignment,(tick>0?QString("+"):QString())+QString::number(tick));}
 if((54%step)!=0)p.drawText(QRectF(labelX,bottom-lineHeight/2.,32,lineHeight),labelAlignment,"-36");
 const QString unit=config_.mode==5?QCoreApplication::translate("MainWindow","Tempo (s)"):(config_.mode==0||config_.mode==4)?QCoreApplication::translate("MainWindow","Amplitude"):config_.mode>=6?QCoreApplication::translate("MainWindow","dBFS"):QCoreApplication::translate("MainWindow","dBFS / bin");
 p.drawText(QPointF(plot.left(),20),unit);const double titleX=plot.left()+p.fontMetrics().horizontalAdvance(unit)+16;
 p.drawText(QRectF(titleX,3,std::max(0.0,width()-titleX-(peakButton_->isVisible()?84:12)),22),Qt::AlignLeft|Qt::AlignVCenter,p.fontMetrics().elidedText(title_,Qt::ElideRight,std::max(1,int(width()-titleX-(peakButton_->isVisible()?84:12)))));
 if(config_.mode==6||config_.mode==7){
   const double fraction=motion_->isActive()?needle_:std::clamp((meterDb_+60)/60,0.0,1.0);QRectF meter=config_.mode==6?vuGeometry():plot.adjusted(8,2,-8,-2);
   if(config_.mode==6){
    QLinearGradient frame(meter.topLeft(),meter.bottomLeft());frame.setColorAt(0,QColor("#74716b"));frame.setColorAt(.09,QColor("#222222"));frame.setColorAt(.9,QColor("#111111"));frame.setColorAt(1,QColor("#68645c"));p.setBrush(frame);p.setPen(QPen(QColor("#999182"),1));p.drawRoundedRect(meter,8,8);
    // Recessed cream dial with concave clearances around four full-size screw heads.
    const double screwRadius=std::clamp(meter.height()*.044,4.8,9.5),edge=screwRadius+3;
    QRectF face=meter.adjusted(edge+3,edge+3,-edge-3,-edge-3);QPainterPath facePath;facePath.addRoundedRect(face,4,4);
    QList<QPointF> corners={meter.topLeft()+QPointF(edge,edge),meter.topRight()+QPointF(-edge,edge),meter.bottomLeft()+QPointF(edge,-edge),meter.bottomRight()+QPointF(-edge,-edge)};
    for(const auto& corner:corners){QPainterPath recess;recess.addEllipse(corner,screwRadius+3,screwRadius+3);facePath=facePath.subtracted(recess);}
    QRadialGradient paper(face.center()-QPointF(0,face.height()*.2),face.width()*.7);paper.setColorAt(0,QColor("#fff0bd"));paper.setColorAt(.65,QColor("#edcf87"));paper.setColorAt(1,QColor("#bd9454"));p.setBrush(paper);p.setPen(QPen(QColor("#080808"),2.5));p.drawPath(facePath);
    const QPointF pivot(face.center().x(),face.bottom()+1);const double rx=face.width()*.43,ry=face.height()*.30,arcBase=face.top()+face.height()*.56;
    auto point=[&](double value,double outward){double a=(150-120*value)*3.141592653589793/180;return QPointF(face.center().x()+(rx+outward)*std::cos(a),arcBase-(ry+outward)*std::sin(a));};
    p.save();p.setClipPath(facePath);p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#202019"),1.5));QPainterPath arc;arc.moveTo(point(0,0));for(int i=1;i<=60;i++)arc.lineTo(point(i/60.,0));p.drawPath(arc);
    QFont font("Segoe UI");font.setPixelSize(std::clamp(int(face.height()*.10),9,17));font.setBold(true);p.setFont(font);
    const double tick=std::clamp(face.height()*.065,4.,10.);
    for(int i=0;i<=10;i++)p.drawLine(point(i/10.,0),point(i/10.,i%2?tick*.6:tick));
    for(double value:{0.,.4,.8,1.}){auto pos=point(value,tick+font.pixelSize()*.85);p.drawText(QRectF(pos.x()-20,pos.y()-font.pixelSize()*.6,40,font.pixelSize()*1.3),Qt::AlignCenter,QString::number(-60+int(value*60)));}
    p.drawText(QRectF(face.left(),face.top()+face.height()*.57,face.width(),22),Qt::AlignCenter,"dBFS");
    // Tapered pointer reaches the scale; broad semicircular hub remains clipped by the bottom bezel.
    QPointF tip=point(fraction,1.5),direction=tip-pivot;double length=std::max(1.,std::hypot(direction.x(),direction.y()));QPointF normal(-direction.y()/length,direction.x()/length);double halfWidth=std::clamp(face.height()*.018,1.4,3.0);
    QPolygonF needle;needle<<pivot+normal*halfWidth<<tip<<pivot-normal*halfWidth;p.setPen(Qt::NoPen);p.setBrush(QColor("#b62d1c"));p.drawPolygon(needle);
    double hubRadius=std::clamp(face.height()*.13,10.,23.);QRadialGradient hub(pivot-QPointF(2,3),hubRadius);hub.setColorAt(0,QColor("#68665f"));hub.setColorAt(.4,QColor("#252524"));hub.setColorAt(1,QColor("#111111"));p.setBrush(hub);p.setPen(QPen(QColor("#8e887a"),1.5));p.drawEllipse(pivot,hubRadius,hubRadius);p.restore();
    for(const auto& corner:corners){QRadialGradient screw(corner-QPointF(screwRadius*.3,screwRadius*.3),screwRadius*1.5);screw.setColorAt(0,QColor("#f1f0e9"));screw.setColorAt(.55,QColor("#9a9890"));screw.setColorAt(1,QColor("#3e3c37"));p.setBrush(screw);p.setPen(QPen(QColor("#161616"),1.2));p.drawEllipse(corner,screwRadius,screwRadius);p.setPen(QPen(QColor("#252522"),std::max(1.,screwRadius*.22)));p.drawLine(corner+QPointF(-screwRadius*.6,screwRadius*.3),corner+QPointF(screwRadius*.6,-screwRadius*.3));}
    p.setPen(meterClip_?QColor("#d80000"):QColor("#3b2f21"));font.setPixelSize(std::clamp(int(face.height()*.08),8,12));p.setFont(font);p.drawText(face.adjusted(7,0,-6,-3),Qt::AlignRight|Qt::AlignBottom,(meterClip_?QString("CLIP · "):QString())+QString::number(meterNumberDb_,'f',0));
   }else{int count=40;for(int i=0;i<count;i++){double level=i/double(count);QColor color=level<.65?QColor("#36d75b"):level<.82?QColor("#efdb37"):level<.94?QColor("#ff921e"):QColor("#f04545");p.fillRect(QRectF(meter.left()+i*meter.width()/count,meter.center().y()-10,meter.width()/count-2,20),i<count*fraction?color:panel_.lighter(160));}p.setPen(text_);p.drawText(meter,Qt::AlignHCenter|Qt::AlignBottom,QString::number(meterNumberDb_,'f',0)+" dBFS");}
   return;
 }
 const QRectF fullPlot=plot;QRectF history;
 if(config_.mode==2){double split=plot.top()+plot.height()*0.60;history=QRectF(plot.left(),split+5,plot.width(),plot.bottom()-split-5);plot.setBottom(split);}
 p.setFont(QFont("Segoe UI",8));p.setPen(text_);
 const bool spectral=config_.mode==1||config_.mode==2||config_.mode==3||config_.mode==5;
 double maxHz=spanHz(),firstHz=this->firstHz();
 lastPlot_=plot;lastFirstHz_=firstHz;lastSpanHz_=maxHz;lastSpectral_=spectral&&config_.mode!=5;
 auto fy=[&](double db){return plot.bottom()-std::clamp((db-config_.floor)/(config_.ceiling-config_.floor),0.0,1.0)*plot.height();};
 for(int j=0;j<=4;j++){
   double y=plot.top()+plot.height()*j/4;p.setPen(QPen(QColor(text_.red(),text_.green(),text_.blue(),30),1));p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));
   p.setPen(text_);p.drawText(QRectF(outputSide_?16:63,y-7,26,14),Qt::AlignRight,config_.mode==5?QString::number(j*128*rowPeriodMs_/4000.0,'f',1):spectral?QString::number(config_.ceiling-(config_.ceiling-config_.floor)*j/4,'f',0):QString::number(1.0-j*(config_.mode==4?0.25:0.5),'f',1));
 }
 if(spectral&&config_.mode!=5)for(double hz:config_.notches)if(hz>firstHz&&hz<firstHz+maxHz){const double x=plot.left()+plot.width()*(hz-firstHz)/maxHz;p.save();p.setPen(QPen(QColor(240,80,80,200),1.5,Qt::DashLine));p.drawLine(QPointF(x,plot.top()),QPointF(x,plot.bottom()));p.restore();}
 if(config_.mode==5){
   p.drawImage(plot,waterfall_);
 }else if(spectral&&!db_.empty()){
   if(config_.mode==3){
     const int bars=48;for(int b=0;b<bars;b++){
       double low=firstHz+maxHz*b/double(bars);
       double high=firstHz+maxHz*(b+1)/double(bars);
       int k0=std::clamp(int(low*n_/rate_),0,int(db_.size())-1),k1=std::clamp(int(high*n_/rate_)+1,k0+1,int(db_.size()));
       float peak=*std::max_element(db_.begin()+k0,db_.begin()+k1);double y=fy(peak);
       const double x=plot.left()+b*plot.width()/bars,w=std::max(1.0,plot.width()/bars-2);
       const double colorLow=config_.barAuto?barFloor_:config_.floor,colorHigh=config_.barAuto?barCeiling_:config_.ceiling;
       auto colorAt=[&](double db){if(!config_.barGradient)return spectrum_;double normalized=std::clamp((db-colorLow)/std::max(1.,colorHigh-colorLow),0.,1.);return normalized<.5?QColor("#36d75b"):normalized<.72?QColor("#efdb37"):normalized<.88?QColor("#ff921e"):QColor("#f04545");};
       if(config_.barStyle==0){if(config_.barGradient){QLinearGradient gradient(0,plot.bottom(),0,plot.top());for(int n=0;n<=100;n++){double db=config_.floor+(config_.ceiling-config_.floor)*n/100.;gradient.setColorAt(n/100.,colorAt(db));}p.fillRect(QRectF(x,y,w,plot.bottom()-y),gradient);}else p.fillRect(QRectF(x,y,w,plot.bottom()-y),spectrum_);}
       else{double step=config_.barStyle==1?std::max(3.0,w):6.0;for(double bottom=plot.bottom();bottom>y;bottom-=step){double top=std::max(y,bottom-step+1),db=config_.floor+(plot.bottom()-top)/plot.height()*(config_.ceiling-config_.floor);p.fillRect(QRectF(x,top,w,std::max(1.0,bottom-top-1)),colorAt(db));}}
       if(config_.peakHold&&peaks_.size()==db_.size()){float held=*std::max_element(peaks_.begin()+k0,peaks_.begin()+k1);p.fillRect(QRectF(x,fy(held)-1,w,2),colorAt(held));}
     }
   }else{
     auto line=[&](const std::vector<float>& values,const QColor& color){QPainterPath path;bool first=true;for(size_t k=0;k<values.size();k++){double hz=double(k)*rate_/n_;if(hz<firstHz)continue;if(hz>firstHz+maxHz)break;QPointF point(plot.left()+(hz-firstHz)/maxHz*plot.width(),fy(values[k]));if(first){path.moveTo(point);first=false;}else path.lineTo(point);}p.setPen(QPen(color,1.3));p.drawPath(path);};
     if(config_.peakHold)line(peaks_,spectrum_.darker(150));line(db_,spectrum_);
   }
 }else if(!samples_.empty()){
   const int count=std::min<int>(samples_.size(),config_.mode==4?8192:1024);int offset=int(samples_.size())-count;
   QPainterPath line;double peak=0;for(int i=offset;i<int(samples_.size());i++)peak=std::max(peak,std::abs(double(samples_[i])));
   double gain=config_.zoom; // waveform zoom is visual only
   for(int i=0;i<count;i++){
      double amplitude=samples_[offset+i];if(config_.mode==4){double m=0;for(int j=i;j<std::min(count,i+32);j++)m=std::max(m,std::abs(double(samples_[offset+j])));amplitude=m;}
      double y=config_.mode==4?plot.bottom()-std::clamp(amplitude*gain,0.0,1.0)*plot.height():plot.center().y()-std::clamp(amplitude*gain,-1.0,1.0)*plot.height()*0.48;
      QPointF point(plot.left()+i*plot.width()/std::max(1,count-1),y);if(i==0)line.moveTo(point);else line.lineTo(point);
   }
   p.setPen(QPen(signal_,1.5));p.drawPath(line);
 }
 if(config_.mode==2){
  p.drawImage(history,waterfall_);p.setPen(QPen(spectrum_,1));p.drawLine(history.topLeft(),history.topRight());
 }
 p.setPen(text_);
 for(int i=0;i<=4;i++){
   double value=spectral?(firstHz+maxHz*i/4):1000.0*(config_.mode==4?8192:1024)/rate_*i/4;
   QString text=spectral?(value>=1000?QString::number(value/1000,'f',1)+" kHz":QString::number(value,'f',0)+" Hz"):QString::number(value,'f',1)+" ms";
   p.drawText(QRectF(std::clamp(plot.left()+i*plot.width()/4-28,0.0,double(width()-62)),fullPlot.bottom()+5,60,17),Qt::AlignCenter,text);
 }
}

void ScopeWidget::recolor(){if(waterfall_.isNull())return;QList<QRgb> colors;QColor stops[]={waterLow_,QColor("#1651a1"),QColor("#10baaf"),QColor("#58d758"),waterHigh_};const char* palettes[4][5]={{"#000000","#15106b","#00aeb8","#e8e529","#ff3018"},{"#000000","#621779","#df3e26","#ffc747","#ffffff"},{"#010a20","#12357f","#247ed0","#51d8e0","#ffffff"},{"#000000","#404040","#808080","#c0c0c0","#ffffff"}};if(config_.palette>=1&&config_.palette<=4)for(int k=0;k<5;k++)stops[k]=QColor(palettes[config_.palette-1][k]);for(int i=0;i<256;i++){double position=i/255.0*4;int stop=std::min(3,int(position));double t=position-stop;auto blend=[&](int a,int b){return int(a+(b-a)*t);};colors.append(QColor(blend(stops[stop].red(),stops[stop+1].red()),blend(stops[stop].green(),stops[stop+1].green()),blend(stops[stop].blue(),stops[stop+1].blue())).rgb());}waterfall_.setColorTable(colors);}
double ScopeWidget::spanHz()const{return limitHz();}
double ScopeWidget::firstHz()const{return 0;}
void ScopeWidget::wheelEvent(QWheelEvent* e){QWidget::wheelEvent(e);}
void ScopeWidget::mousePressEvent(QMouseEvent* e){if(e->button()==Qt::LeftButton&&(config_.mode==6||config_.mode==7)){if(e->position().x()>width()-23&&e->position().y()>height()-23){resizing_=true;resizeStart_=e->globalPosition().toPoint();resizeHeight_=height();return;}if(e->position().x()>80){emit visualModeRequested(config_.mode==6?7:6);return;}}dragStart_=e->position();dragPan_=pan_;}
void ScopeWidget::mouseMoveEvent(QMouseEvent* e){if(resizing_){emit visualHeightChanged(std::clamp(resizeHeight_+e->globalPosition().toPoint().y()-resizeStart_.y(),135,500));return;}if(!(e->buttons()&Qt::LeftButton))return;double space=limitHz()-spanHz();if(space>0){pan_=std::clamp(dragPan_-(e->position().x()-dragStart_.x())/std::max(1,width()-68)*spanHz()/space,0.0,1.0);waterfall_=QImage();update();emit mouseViewChanged(mouseZoom_,pan_);}}
void ScopeWidget::mouseReleaseEvent(QMouseEvent* e){resizing_=false;QWidget::mouseReleaseEvent(e);}
void ScopeWidget::contextMenuEvent(QContextMenuEvent* e){QMenu menu(this);QString menuAccent=property("menuAccent").toString(),menuText=property("menuText").toString(),menuBorder=property("menuBorder").toString();if(menuAccent.isEmpty())menuAccent="#1468a8";if(menuText.isEmpty())menuText="white";if(menuBorder.isEmpty())menuBorder="#707078";QPalette pal=palette();pal.setColor(QPalette::Window,panel_);pal.setColor(QPalette::Base,panel_);pal.setColor(QPalette::Text,text_);pal.setColor(QPalette::WindowText,text_);pal.setColor(QPalette::ButtonText,text_);menu.setPalette(pal);menu.setStyleSheet("QMenu{background:"+panel_.name()+";color:"+text_.name()+";border:1px solid "+menuBorder+";padding:4px;}QMenu::item{padding:6px 16px;background:transparent;color:"+text_.name()+";}QMenu::item:selected{background:"+menuAccent+";color:"+menuText+";}QMenu::item:disabled{color:#888888;}");if(lastSpectral_&&lastPlot_.contains(e->pos())&&lastSpanHz_>0){const double hz=lastFirstHz_+lastSpanHz_*(e->pos().x()-lastPlot_.left())/lastPlot_.width();connect(menu.addAction(QCoreApplication::translate("MainWindow","Pôr notch em %1 Hz").arg(hz,0,'f',0)),&QAction::triggered,this,[this,hz]{emit notchRequested(hz);});}
 if(!config_.notches.empty())connect(menu.addAction(QCoreApplication::translate("MainWindow","Tirar todos os notches")),&QAction::triggered,this,[this]{emit notchClearRequested();});
 if(lastSpectral_||!config_.notches.empty())menu.addSeparator();
 const QStringList names={QCoreApplication::translate("MainWindow","Só saída"),QCoreApplication::translate("MainWindow","Entrada e saída"),QCoreApplication::translate("MainWindow","Só entrada"),QCoreApplication::translate("MainWindow","Esconder visualizações")};for(int i=0;i<names.size();i++)connect(menu.addAction(names[i]),&QAction::triggered,this,[this,i]{emit monitorLayoutRequested(i);});menu.addSeparator();connect(menu.addAction(QCoreApplication::translate("MainWindow","Definições desta visualização…")),&QAction::triggered,this,[this]{emit settingsRequested(config_.mode==3?"visual/bars":config_.mode==5?"visual/water":config_.mode==1||config_.mode==2?"visual/spectrum":config_.mode>=6?"visual/vu":"visual/time");});menu.exec(e->globalPos());}
void ScopeWidget::mouseDoubleClickEvent(QMouseEvent*){mouseZoom_=1;pan_=0;waterfall_=QImage();update();emit mouseViewChanged(mouseZoom_,pan_);}

double ScopeWidget::limitHz()const{return config_.maxHz<=0?rate_*0.5:std::min(config_.maxHz,rate_*0.5);}

QRectF ScopeWidget::vuGeometry()const{QRectF available=outputSide_?QRectF(rect()).adjusted(20,32,-76,-28):QRectF(rect()).adjusted(76,32,-20,-28);double w=std::min(available.width(),available.height()*16/9.);double h=w*9/16.;return QRectF(outputSide_?available.right()-w:available.left(),available.center().y()-h/2,w,h);}
