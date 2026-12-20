#pragma once
#include <QLayout>
#include <QWidgetItem>
#include <QStyle>
// Wrap compact controls as the available logical width changes.
class FlowLayout:public QLayout {
public:
 explicit FlowLayout(QWidget* p=nullptr,int spacing=6):QLayout(p){setContentsMargins(0,0,0,0);setSpacing(spacing);}
 ~FlowLayout(){while(auto* i=takeAt(0))delete i;}
 void addItem(QLayoutItem* item)override{items_.append(item);}
 int count()const override{return items_.size();}
 QLayoutItem* itemAt(int i)const override{return items_.value(i,nullptr);}
 QLayoutItem* takeAt(int i)override{return i>=0&&i<items_.size()?items_.takeAt(i):nullptr;}
 Qt::Orientations expandingDirections()const override{return {};}
 bool hasHeightForWidth()const override{return true;}
 int heightForWidth(int w)const override{return layout(QRect(0,0,w,0),true);}
 QSize sizeHint()const override{return minimumSize();}
 QSize minimumSize()const override{QSize s;for(auto* i:items_)s=s.expandedTo(i->minimumSize());return s;}
 void setGeometry(const QRect& r)override{QLayout::setGeometry(r);layout(r,false);}
private:
 int layout(QRect r,bool test)const{
  int x=r.x(),y=r.y(),h=0;QList<QPair<QLayoutItem*,QRect>> row;
  auto flush=[&]{if(!test)for(const auto& cell:row){QRect box=cell.second;box.moveTop(y+(h-box.height())/2);cell.first->setGeometry(box);}row.clear();};
  for(auto* item:items_){if(item->widget()&&!item->widget()->isVisibleTo(parentWidget()))continue;QSize size=item->sizeHint();size.setWidth(std::min(size.width(),r.width()));if(x>r.x()&&x+size.width()>r.right()+1){flush();x=r.x();y+=h+spacing();h=0;}row.append(qMakePair(item,QRect(QPoint(x,y),size)));x+=size.width()+spacing();h=std::max(h,size.height());}flush();return y+h-r.y();
 }
 QList<QLayoutItem*> items_;
};
