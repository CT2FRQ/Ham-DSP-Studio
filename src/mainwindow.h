#pragma once
#include <QMainWindow>
#include <QMap>
#include <QJsonObject>
#include <QTranslator>
#include <QColor>
#include <memory>
#include <QPointer>
#include "audioengine.h"
#include "meterballistics.h"
#include <QElapsedTimer>
class QBoxLayout;class QNetworkAccessManager;class NrTabBar;class ChainWidget;class QSplitter;class QComboBox;class QLabel;class QToolButton;class QPushButton;class QCheckBox;class QSlider;class QProgressBar;class QTabBar;class QStackedWidget;class QDialog;class QTabWidget;class ScopeWidget;
struct ParamDef {QString key,label;int mode,id;double value,minimum,maximum,step;int decimals;QStringList choices;bool supported=true;};
class MainWindow final:public QMainWindow {
 Q_OBJECT
public:
 explicit MainWindow(QString configDir={},QWidget* parent=nullptr);~MainWindow()override;
 QJsonObject profile()const;
 bool applyProfile(const QJsonObject&,QString* error=nullptr);
 bool runUiTests(const QString& directory);
 void selectMode(int);
 void startServices(); // V2.7.15: update check and desktop shortcut, only in normal use (not in tests)
private:
 std::unique_ptr<AudioEngine> audio_;
 uint64_t lastRecoverySeen_=0;
 QString configDir_,language_="pt_PT",currentProfile_;
 QByteArray autosaved_;QWidget* autoMeter_=nullptr;int notchNext_=1,nbSeen_=0;QStringList nbLog_,nbFound_;QString userDir_; // autoMeter_ (V27.4): noise / signal / switch point, like the Thetis squelch; // V27.2: Documentos\NR DSP Studio, shared by every version
 QMap<QString,QWidget*> controls_;QMap<QString,QVariant> defaults_;
 QMap<QString,QString> colors_;
 QTranslator translator_;
 QByteArray savedProfileState_;
 QList<ParamDef> params_;
 QWidget *routes_=nullptr,*gainArea_=nullptr;
 QToolButton* routesToggle_=nullptr;QPushButton* start_=nullptr;
 QToolButton *record_=nullptr,*recordPause_=nullptr,*recordStop_=nullptr;
 QLabel *state_=nullptr,*status_=nullptr,*metrics_=nullptr,*levelerGain_=nullptr,*inputAgcGain_=nullptr,*autoState_=nullptr;
 QSlider *gainIn_=nullptr,*gainOut_=nullptr;QLabel *gainInText_=nullptr,*gainOutText_=nullptr,*peakIn_=nullptr,*peakOut_=nullptr;
 QProgressBar *meterIn_=nullptr,*meterOut_=nullptr;
 NrTabBar* tabs_=nullptr;QStackedWidget* parameters_=nullptr;ScopeWidget* scope_=nullptr;ScopeWidget* scopeIn_=nullptr;ChainWidget* chain_=nullptr;QSplitter* visualPair_=nullptr;QWidget* inputVisualBox_=nullptr;QWidget* outputVisualBox_=nullptr;
 QComboBox *input_=nullptr,*output_=nullptr;
 MeterBallistics inMeter_,outMeter_;QElapsedTimer meterClock_;double latencyDisplay_=0,latencyDisplayMs_=0;double detectorDisplay_=-120,detectorDisplayMs_=0,levelerDisplay_=-120;
 QElapsedTimer recordingBlink_;bool recordingWasActive_=false,recordArmed_=false;
 // V27: DSP load, one point per second for the last five minutes, with the filter in use.
 QVector<double> dspHistory_;QVector<QString> dspFilter_;double dspSum_=0,dspMs_=0;int dspCount_=0;
 void recordingWarning(const QString& text);
 QComboBox* driver_=nullptr; // V27: choose the driver first, then its devices
 bool loading_=false,autoPaused_=false,autoWasConfigured_=false;int mode_=0;
 void addFoldButton(const QString&,QBoxLayout*,QWidget*);void updateFunctionFrames();
 void build();void createParameters();void refreshDevices();void startStop();void startProblem(const QString& text);void updateAudio();void applyControls();
 QPointer<QDialog> settingsDialog_;
 void showSettings(const QString& section={});void navigateSettings(const QString& section);void applyTheme();void setLanguage(const QString&);void retranslate();
 QByteArray settingsFingerprint()const;void toggleRecording();void updateRecording();QString recordingDirectory()const;
 void restoreTheme();void saveSession();void loadSession();void restoreGeometrySafe(const QJsonObject&);
 QWidget* number(const ParamDef&);QWidget* bind(const QString&,QWidget*,const QVariant&);
 QVariant value(const QString&)const;void setValue(const QString&,const QVariant&);
 void clickNrTab(int,bool);void resetNrPage();
 void defaultsFor(int);void saveProfile(bool saveAs);void loadProfileFile(const QString&);
 QString profileDir()const;QString modelPath()const;
 QJsonObject controlsJson()const;
 void routeLock(bool running);void refreshHelp();
 QLabel* version_=nullptr;QNetworkAccessManager* net_=nullptr;QJsonObject appState_;
 void applyPanelVisibility();void loadAppState();void saveAppState();void updateVersionLabel();void checkForUpdate(bool manual,bool atStart=false);void checkDesktopShortcut();
protected:bool eventFilter(QObject*,QEvent*)override;void resizeEvent(QResizeEvent*)override;void showEvent(QShowEvent*)override;void closeEvent(QCloseEvent*)override;
};
