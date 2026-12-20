#pragma once
#include <QWidget>
#include <QPainter>
#include <QImage>
#include <QImageReader>
#include <cmath>
// Lightweight procedural materials; no external assets, downloads or GPU shader.
class MaterialSurface:public QWidget {
 QPixmap texture_;QColor base_;int kind_=-1;QString path_;
public:
 using QWidget::QWidget;
 void setMaterial(int kind,const QString& path,QColor base){
  if(kind_==kind&&path_==path&&base_==base)return;kind_=kind;path_=path;base_=base;texture_=QPixmap();
  if(kind==7){QImageReader reader(path);QSize size=reader.size();if(size.isValid()&&qint64(size.width())*size.height()<=40000000){reader.setAutoTransform(true);reader.setScaledSize(size.scaled(1920,1080,Qt::KeepAspectRatio));texture_=QPixmap::fromImage(reader.read());}update();return;}
  if(kind==0){update();return;}
  QImage tile(256,256,QImage::Format_RGB32);
  auto noise=[](int x,int y){unsigned n=unsigned(x)*374761393u+unsigned(y)*668265263u;n=(n^(n>>13))*1274126177u;return double(n&65535)/65535.;};
  for(int y=0;y<256;y++)for(int x=0;x<256;x++){
   double n=noise(x,y),v=0;QColor c;
   if(kind==1){int weave=((x/8)+(y/8))%2;v=24+weave*9+(weave?(x%8):(y%8))*1.5+n*3;c=QColor(v,v+1,v+2);}
   else if(kind==2){v=8+n*3;c=QColor(v,v,v);}
   else if(kind==3){v=75+10*noise(0,y)+3*std::sin(y*.7)+n*3;c=QColor(v,v+2,v+4);}
   else if(kind==4){v=40+12*std::sin((x+y)*.025)+n*5;c=QColor(v,v+2,v+5);}
   else if(kind==5){v=12+std::pow(n,10)*55+noise(x/4,y/4)*10;c=QColor(v,v+1,v+2);}
   else{double vein=std::pow(.5+.5*std::sin(x*.048+y*.035+2*std::sin(y*.04)),16);v=vein*48;c=QColor(205-v+n*5,153-v+n*5,163-v+n*5);}
   tile.setPixelColor(x,y,c);
  }
  texture_=QPixmap::fromImage(tile);update();
 }
protected:
 void paintEvent(QPaintEvent*)override{QPainter p(this);p.fillRect(rect(),base_);if(texture_.isNull())return;if(kind_==7){QSize s=texture_.size().scaled(size(),Qt::KeepAspectRatioByExpanding);QRect target(QPoint((width()-s.width())/2,(height()-s.height())/2),s);p.drawPixmap(target,texture_);}else p.drawTiledPixmap(rect(),texture_);}
};
