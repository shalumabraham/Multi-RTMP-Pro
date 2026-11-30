#pragma once

#include <QDockWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QVector>
#include <QString>
#include <obs.h>

struct RtmpTarget {
    QString name;
    QString url;
    QString key;
    obs_output_t *output = nullptr;
    obs_service_t *service = nullptr;
    bool active = false;
};

class MultiRtmpDock : public QDockWidget {
    Q_OBJECT

public:
    explicit MultiRtmpDock(QWidget *parent = nullptr);
    ~MultiRtmpDock();

private slots:
    void onAddStreamClicked();
    void onRemoveStreamClicked();
    void onStartAllClicked();
    void onStopAllClicked();

private:
    QLineEdit *nameInput;
    QLineEdit *urlInput;
    QLineEdit *keyInput;
    QListWidget *streamList;
    QPushButton *addBtn;
    QPushButton *removeBtn;
    QPushButton *startAllBtn;
    QPushButton *stopAllBtn;

    QVector<RtmpTarget> targets;
    obs_encoder_t *videoEncoder = nullptr;
    obs_encoder_t *audioEncoder = nullptr;

    void applyStudioTheme();
    void updateListDisplay();
    bool startTargetStream(RtmpTarget &target);
    void stopTargetStream(RtmpTarget &target);
};

