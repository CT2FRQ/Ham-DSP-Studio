#pragma once
#include <QWidget>
#include <QColor>
#include <QImage>
#include <QElapsedTimer>
#include <array>
#include <optional>
#include <atomic>
#include <thread>
#include <mutex>
#include <condition_variable>
#include "spectrum.h"
#include <QSlider>
#include <QToolButton>
#include <QLabel>
class QTimer;
struct VisualConfig {int mode=0,fft=4096,window=0,zoom=1;double maxHz=10000,smoothing=0.45,floor=-100,ceiling=0;bool peakHold=false;int signalId=0;int barStyle=0;bool barGradient=false,waterAuto=true;double waterFloor=-100,waterCeiling=-20;bool barAuto=false;double waterSpeed=20;int palette=0;std::vector<double> notches;};
class ScopeWidget final:public QWidget {
 Q_OBJECT
public:
 explicit ScopeWidget(QWidget* parent=nullptr);~ScopeWidget() override;
 void setData(std::vector<float> samples,int rate,const VisualConfig& config);
 void setSamples(const std::array<float,256>& samples);
 void setVisualMode(int mode){config_.mode=mode;update();}
 void setZoom(int zoom){config_.zoom=std::max(1,zoom);update();}
 void setTheme(const QColor& signal,const QColor& panel,const QColor& text,const QColor& spectrum=QColor());
 void setWaterColors(const QColor& low,const QColor& high);
 void setMonitorTitle(const QString& title){title_=title;update();}
 void setGainColor(const QColor& color);void setOutputSide(bool right){outputSide_=right;update();}
 QSlider* gainSlider()const{return gainSlider_;}
 QToolButton* peakButton()const{return peakButton_;}
 void syncControls();
 void setMeter(double db,bool clip,double number=999){meterDb_=db;meterNumberDb_=number==999?db:number;meterClip_=clip;update();}
 size_t queuedVisualResults(){std::lock_guard<std::mutex> lock(mutex_);return latestResult_?1:0;}
 uint64_t computedFrames()const{return computedFrames_.load();}
 int visualMode()const{return config_.mode;}
 QRectF vuGeometry()const;
 QPair<double,double> colorRange()const{return {barFloor_,barCeiling_};}
 bool peakVisible()const{return peakButton_->isVisible();}
 bool peakEnabled()const{return config_.peakHold;}
 void setVisualHeight(int h){setFixedHeight(std::clamp(h,135,500));}
 void setMouseView(double zoom,double pan){mouseZoom_=zoom;pan_=pan;waterfall_=QImage();update();}
 QPair<double,double> frequencyRange()const{return {firstHz(),firstHz()+spanHz()};}
 signals:void mouseViewChanged(double zoom,double pan);void visualModeRequested(int mode);void monitorLayoutRequested(int layout);void visualHeightChanged(int height);void visualWidthChanged(int width);void settingsRequested(const QString& section);void notchRequested(double hz);void notchClearRequested();
public:
 double computeMs()const noexcept{return computeMs_;}
private:QRectF lastPlot_;double lastFirstHz_=0,lastSpanHz_=0;bool lastSpectral_=false;
protected:void paintEvent(QPaintEvent*) override;void resizeEvent(QResizeEvent*)override;void contextMenuEvent(QContextMenuEvent*)override;void wheelEvent(QWheelEvent*)override;void mousePressEvent(QMouseEvent*)override;void mouseMoveEvent(QMouseEvent*)override;void mouseReleaseEvent(QMouseEvent*)override;void mouseDoubleClickEvent(QMouseEvent*)override;
private:
 struct Result{std::vector<float> samples,db,peaks;int rate=48000,n=4096;double ms=0;VisualConfig config;};
 std::atomic<uint64_t> computedFrames_{0};std::optional<Result> latestResult_;bool deliveryQueued_=false;
 void deliver();void work();void recolor();double spanHz()const;double limitHz()const;double firstHz()const;
 double mouseZoom_=1,pan_=0;QPointF dragStart_;double dragPan_=0;
 QColor signal_="#ff7900",spectrum_="#ffb35c",panel_="#19191d",text_="#f3f3f3";
 QColor waterLow_="#07172e",waterHigh_="#ffdf48";QString title_;QSlider* gainSlider_=nullptr;QToolButton* peakButton_=nullptr;QLabel* gainLabel_=nullptr;
 double meterDb_=-120,meterNumberDb_=-120,waterFloor_=-100,waterCeiling_=-20;bool meterClip_=false,resizing_=false,peakIconChecked_=false;QPoint resizeStart_;int resizeHeight_=0;
 bool outputSide_=false;double waterAccumulator_=0;qint64 waterLastMs_=0;
 QWidget* resizeGrip_=nullptr;QTimer* motion_=nullptr;QElapsedTimer motionClock_;double needle_=0,needleSpeed_=0,barFloor_=-100,barCeiling_=-20;bool barRangeReady_=false;
 VisualConfig config_,pendingConfig_;int pendingRate_=48000;
 std::vector<float> samples_,pending_,db_,peaks_;
 int rate_=48000,n_=4096;double computeMs_=0;
 QImage waterfall_;QElapsedTimer visualClock_;qint64 lastFrameMs_=0;double rowPeriodMs_=50;
 std::mutex mutex_;std::condition_variable cv_;bool stop_=false,ready_=false;
 std::thread worker_;
};
