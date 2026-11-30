#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QListWidget>
#include <QCheckBox>
#include <QComboBox>
#include <QSpinBox>
#include <QLabel>
#include <QTimer>
#include <QList>
#include <obs.h>
#include <obs-frontend-api.h>

struct StreamTarget {
    QString name;
    QString url;
    QString key;
    bool customBitrate = false;
    int bitrateKbps = 2500;
    int audioTrack = 1;
    obs_output_t *output = nullptr;
    obs_service_t *service = nullptr;
    obs_encoder_t *customVideoEncoder = nullptr;
    obs_encoder_t *customAudioEncoder = nullptr;
    bool active = false;
    bool userRequestedStart = false;
    int retryTicks = 0;
    int liveSeconds = 0;
};

class MultiRtmpDock : public QWidget {
    Q_OBJECT

public:
    explicit MultiRtmpDock(QWidget *parent = nullptr);
    ~MultiRtmpDock();

private slots:
    void onAddStreamPopup();
    void onEditStreamPopup();
    void onRemoveStream();
    void onQuickBitrateApply();
    void onSelectionChanged(int row);
    void onStartSelected();
    void onStopSelected();
    void onStartAll();
    void onStopAll();
    void onHealthTick();

private:
    void setupUi();
    void openStreamDialog(int editIndex);
    void loadConfig();
    void saveConfig();
    void refreshList();
    void updateTopStatusBar();
    void startTarget(int index);
    void stopTarget(int index, bool manualStop = true);
    static void onFrontendEvent(enum obs_frontend_event event, void *private_data);

    QPushButton *addBtn = nullptr;
    QPushButton *editBtn = nullptr;
    QPushButton *removeBtn = nullptr;
    QListWidget *streamList = nullptr;
    QSpinBox *quickBitrateSpin = nullptr;
    QPushButton *quickApplyBtn = nullptr;
    QCheckBox *syncMainCheck = nullptr;
    QLabel *liveStatusBar = nullptr;
    QLabel *alertBanner = nullptr;
    QTimer *healthTimer = nullptr;

    QList<StreamTarget> targets;
};
