#pragma once

#include <QDockWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QCheckBox>
#include <QTimer>
#include <QVector>
#include <QString>
#include <obs.h>

enum class StreamState {
    Ready,
    Live,
    Reconnecting,
    Disconnected
};

struct RtmpTarget {
    QString name;
    QString url;
    QString key;
    obs_output_t *output = nullptr;
    obs_service_t *service = nullptr;
    bool shouldBeRunning = false;
    StreamState state = StreamState::Ready;
};

class MultiRtmpDock : public QDockWidget {
    Q_OBJECT

public:
    explicit MultiRtmpDock(QWidget *parent = nullptr);
    ~MultiRtmpDock();

private slots:
    void onAddStreamClicked();
    void onRemoveStreamClicked();
    void onStartSelectedClicked();
    void onStopSelectedClicked();
    void onStartAllClicked();
    void onStopAllClicked();
    void onMonitorTick();

private:
    QLabel *alertBanner;
    QLineEdit *nameInput;
    QLineEdit *urlInput;
    QLineEdit *keyInput;
    QCheckBox *syncMainCheck;
    QListWidget *streamList;
    QPushButton *addBtn;
    QPushButton *removeBtn;
    QPushButton *startOneBtn;
    QPushButton *stopOneBtn;
    QPushButton *startAllBtn;
    QPushButton *stopAllBtn;

    QTimer *monitorTimer;
    QVector<RtmpTarget> targets;
    obs_encoder_t *videoEncoder = nullptr;
    obs_encoder_t *audioEncoder = nullptr;
    bool lastMainStreamingState = false;

    void applyColorfulStudioTheme();
    void ensureEncoders();
    void releaseEncodersIfIdle();
    void updateListDisplay();
    bool startTargetStream(RtmpTarget &target);
    void stopTargetStream(RtmpTarget &target);
};
