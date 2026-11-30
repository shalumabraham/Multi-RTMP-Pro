#include "rtmp-dock.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QMessageBox>

MultiRtmpDock::MultiRtmpDock(QWidget *parent) : QWidget(parent) {
    setupUi();
    loadConfig();
    refreshList();

    healthTimer = new QTimer(this);
    connect(healthTimer, &QTimer::timeout, this, &MultiRtmpDock::onHealthTick);
    healthTimer->start(2000);

    obs_frontend_add_event_callback(MultiRtmpDock::onFrontendEvent, this);
}

MultiRtmpDock::~MultiRtmpDock() {
    healthTimer->stop();
    obs_frontend_remove_event_callback(MultiRtmpDock::onFrontendEvent, this);
    for (int i = 0; i < targets.size(); ++i) {
        stopTarget(i, true);
    }
    saveConfig();
}

void MultiRtmpDock::setupUi() {
    this->setStyleSheet(
        "QWidget { background-color: #0B1120; color: #F8FAFC; font-family: -apple-system, 'Segoe UI', sans-serif; }"
        "QPushButton { border-radius: 6px; padding: 8px 12px; font-weight: 700; font-size: 12px; }"
        "QListWidget { background-color: #131C31; border: 1px solid #1E293B; border-radius: 8px; padding: 4px; }"
        "QListWidget::item { padding: 8px; border-bottom: 1px solid #1E293B; border-radius: 4px; }"
        "QListWidget::item:selected { background-color: #1E3A8A; color: #FFFFFF; }"
    );

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    auto *header = new QHBoxLayout();
    auto *title = new QLabel("📡 MULTI-RTMP PRO");
    title->setStyleSheet("font-size: 14px; font-weight: 800; color: #38BDF8;");
    auto *badge = new QLabel("PRO v2.0");
    badge->setStyleSheet("background-color: #064E3B; color: #34D399; border-radius: 8px; padding: 2px 8px; font-size: 10px; font-weight: 800;");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(badge);
    layout->addLayout(header);

    alertBanner = new QLabel("");
    alertBanner->setWordWrap(true);
    alertBanner->setVisible(false);
    alertBanner->setStyleSheet("background-color: #7F1D1D; color: #FECACA; border: 1px solid #EF4444; border-radius: 6px; padding: 6px; font-weight: bold; font-size: 11px;");
    layout->addWidget(alertBanner);

    auto *topBtns = new QHBoxLayout();
    addBtn = new QPushButton("+ Add Stream");
    addBtn->setStyleSheet("background-color: #2563EB; color: white;");
    connect(addBtn, &QPushButton::clicked, this, &MultiRtmpDock::onAddStreamPopup);

    removeBtn = new QPushButton("Remove");
    removeBtn->setStyleSheet("background-color: #334155; color: #E2E8F0;");
    connect(removeBtn, &QPushButton::clicked, this, &MultiRtmpDock::onRemoveStream);

    topBtns->addWidget(addBtn);
    topBtns->addWidget(removeBtn);
    layout->addLayout(topBtns);

    syncMainCheck = new QCheckBox("Auto-Start / Stop with OBS Main Stream");
    syncMainCheck->setChecked(true);
    syncMainCheck->setStyleSheet("color: #CBD5E1; font-size: 12px;");
    layout->addWidget(syncMainCheck);

    streamList = new QListWidget();
    layout->addWidget(streamList);

    auto *selRow = new QHBoxLayout();
    auto *startSelBtn = new QPushButton("▶ Start Selected");
    startSelBtn->setStyleSheet("background-color: #059669; color: white;");
    connect(startSelBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStartSelected);

    auto *stopSelBtn = new QPushButton("■ Stop Selected");
    stopSelBtn->setStyleSheet("background-color: #D97706; color: white;");
    connect(stopSelBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStopSelected);

    selRow->addWidget(startSelBtn);
    selRow->addWidget(stopSelBtn);
    layout->addLayout(selRow);

    auto *allRow = new QHBoxLayout();
    auto *startAllBtn = new QPushButton("🚀 START ALL");
    startAllBtn->setStyleSheet("background-color: #10B981; color: #052E16;");
    connect(startAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStartAll);

    auto *stopAllBtn = new QPushButton("🛑 STOP ALL");
    stopAllBtn->setStyleSheet("background-color: #DC2626; color: white;");
    connect(stopAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStopAll);

    allRow->addWidget(startAllBtn);
    allRow->addWidget(stopAllBtn);
    layout->addLayout(allRow);

    auto *footer = new QLabel("Developed by Shalu Mathew Abraham");
    footer->setAlignment(Qt::AlignCenter);
    footer->setStyleSheet("color: #64748B; font-size: 11px;");
    layout->addWidget(footer);
}

void MultiRtmpDock::onAddStreamPopup() {
    QDialog dlg(this);
    dlg.setWindowTitle("Add RTMP Stream Target");
    dlg.setMinimumWidth(330);
    dlg.setStyleSheet(
        "QDialog { background-color: #0F172A; color: #F8FAFC; }"
        "QLineEdit, QComboBox, QSpinBox { background-color: #1E293B; border: 1px solid #334155; border-radius: 5px; padding: 6px; color: #F8FAFC; }"
        "QLabel { color: #CBD5E1; font-size: 12px; }"
    );

    auto *form = new QFormLayout(&dlg);

    auto *nameEdit = new QLineEdit();
    nameEdit->setPlaceholderText("e.g., Facebook Live / YouTube 2");

    auto *urlEdit = new QLineEdit();
    urlEdit->setPlaceholderText("rtmps://live-api-s.facebook.com:443/rtmp/");

    auto *keyEdit = new QLineEdit();
    keyEdit->setEchoMode(QLineEdit::Password);
    keyEdit->setPlaceholderText("Paste Stream Key");

    auto *bitrateModeCombo = new QComboBox();
    bitrateModeCombo->addItem("Same as OBS (Main Stream)");
    bitrateModeCombo->addItem("Custom Bitrate (Low-Speed Net)");

    auto *bitrateSpin = new QSpinBox();
    bitrateSpin->setRange(500, 15000);
    bitrateSpin->setValue(2500);
    bitrateSpin->setSingleStep(250);
    bitrateSpin->setSuffix(" kbps");
    bitrateSpin->setEnabled(false);

    connect(bitrateModeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), [bitrateSpin](int idx) {
        bitrateSpin->setEnabled(idx == 1);
    });

    auto *audioTrackCombo = new QComboBox();
    for (int t = 1; t <= 6; ++t) {
        audioTrackCombo->addItem(QString("Track %1").arg(t), t);
    }

    form->addRow("Channel Name:", nameEdit);
    form->addRow("RTMP Server URL:", urlEdit);
    form->addRow("Stream Key:", keyEdit);
    form->addRow("Video Bitrate:", bitrateModeCombo);
    form->addRow("Custom kbps:", bitrateSpin);
    form->addRow("Audio Track:", audioTrackCombo);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);

    if (dlg.exec() == QDialog::Accepted) {
        if (nameEdit->text().trimmed().isEmpty() || urlEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Missing Info", "Please enter Channel Name and RTMP URL.");
            return;
        }
        StreamTarget t;
        t.name = nameEdit->text().trimmed();
        t.url = urlEdit->text().trimmed();
        t.key = keyEdit->text().trimmed();
        t.customBitrate = (bitrateModeCombo->currentIndex() == 1);
        t.bitrateKbps = bitrateSpin->value();
        t.audioTrack = audioTrackCombo->currentData().toInt();
        targets.append(t);
        saveConfig();
        refreshList();
    }
}

void MultiRtmpDock::onRemoveStream() {
    int row = streamList->currentRow();
    if (row < 0 || row >= targets.size()) return;
    stopTarget(row, true);
    targets.removeAt(row);
    saveConfig();
    refreshList();
}

void MultiRtmpDock::startTarget(int index) {
    if (index < 0 || index >= targets.size()) return;
    StreamTarget &t = targets[index];
    if (t.active) return;

    t.userRequestedStart = true;

    obs_data_t *srvSettings = obs_data_create();
    obs_data_set_string(srvSettings, "server", t.url.toUtf8().constData());
    obs_data_set_string(srvSettings, "key", t.key.toUtf8().constData());
    t.service = obs_service_create("rtmp_custom", "multi_rtmp_srv", srvSettings, nullptr);
    obs_data_release(srvSettings);

    t.output = obs_output_create("rtmp_output", "multi_rtmp_out", nullptr, nullptr);
    obs_output_set_service(t.output, t.service);

    obs_encoder_t *videoEnc = nullptr;
    if (!t.customBitrate) {
        obs_output_t *mainOut = obs_frontend_get_streaming_output();
        if (mainOut) {
            videoEnc = obs_output_get_video_encoder(mainOut);
            obs_output_release(mainOut);
        }
    }

    if (!videoEnc) {
        obs_data_t *vSettings = obs_data_create();
        obs_data_set_int(vSettings, "bitrate", t.customBitrate ? t.bitrateKbps : 4500);
        obs_data_set_string(vSettings, "rate_control", "CBR");
        t.customVideoEncoder = obs_video_encoder_create("obs_x264", "multi_rtmp_venc", vSettings, nullptr);
        obs_data_release(vSettings);
        obs_encoder_set_video(t.customVideoEncoder, obs_get_video());
        videoEnc = t.customVideoEncoder;
    }
    obs_output_set_video_encoder(t.output, videoEnc);

    obs_data_t *aSettings = obs_data_create();
    obs_data_set_int(aSettings, "bitrate", 160);
    size_t mixerIdx = static_cast<size_t>(qBound(0, t.audioTrack - 1, 5));
    t.customAudioEncoder = obs_audio_encoder_create("ffmpeg_aac", "multi_rtmp_aenc", aSettings, mixerIdx, nullptr);
    obs_data_release(aSettings);
    obs_encoder_set_audio(t.customAudioEncoder, obs_get_audio());
    obs_output_set_audio_encoder(t.output, t.customAudioEncoder, 0);

    if (obs_output_start(t.output)) {
        t.active = true;
        t.retryTicks = 0;
    } else {
        stopTarget(index, false);
    }
    refreshList();
}

void MultiRtmpDock::stopTarget(int index, bool manualStop) {
    if (index < 0 || index >= targets.size()) return;
    StreamTarget &t = targets[index];
    if (manualStop) t.userRequestedStart = false;

    if (t.output) {
        obs_output_stop(t.output);
        obs_output_release(t.output);
        t.output = nullptr;
    }
    if (t.customVideoEncoder) {
        obs_encoder_release(t.customVideoEncoder);
        t.customVideoEncoder = nullptr;
    }
    if (t.customAudioEncoder) {
        obs_encoder_release(t.customAudioEncoder);
        t.customAudioEncoder = nullptr;
    }
    if (t.service) {
        obs_service_release(t.service);
        t.service = nullptr;
    }
    t.active = false;
    refreshList();
}

void MultiRtmpDock::onStartSelected() {
    startTarget(streamList->currentRow());
}

void MultiRtmpDock::onStopSelected() {
    stopTarget(streamList->currentRow(), true);
}

void MultiRtmpDock::onStartAll() {
    for (int i = 0; i < targets.size(); ++i) startTarget(i);
}

void MultiRtmpDock::onStopAll() {
    for (int i = 0; i < targets.size(); ++i) stopTarget(i, true);
}

void MultiRtmpDock::onHealthTick() {
    bool anyDropped = false;
    for (int i = 0; i < targets.size(); ++i) {
        StreamTarget &t = targets[i];
        if (t.active && t.output) {
            if (!obs_output_active(t.output)) {
                anyDropped = true;
                stopTarget(i, false);
            }
        } else if (t.userRequestedStart && !t.active) {
            anyDropped = true;
            t.retryTicks++;
            if (t.retryTicks >= 3) {
                t.retryTicks = 0;
                startTarget(i);
            }
        }
    }

    if (anyDropped) {
        alertBanner->setText("⚠️ NET DROP ALERT: Reconnecting dropped stream automatically...");
        alertBanner->setVisible(true);
    } else {
        alertBanner->setVisible(false);
    }
    refreshList();
}

void MultiRtmpDock::refreshList() {
    int currentRow = streamList->currentRow();
    streamList->clear();
    for (const auto &t : targets) {
        QString status = t.active ? "🟢 LIVE" : (t.userRequestedStart ? "🟡 RETRYING" : "⚪ IDLE");
        QString brText = t.customBitrate ? QString("%1 kbps").arg(t.bitrateKbps) : "Same as OBS";
        QString line = QString("%1  |  %2\nBitrate: %3  •  Audio Track: %4")
                           .arg(status, t.name, brText)
                           .arg(t.audioTrack);
        streamList->addItem(line);
    }
    if (currentRow >= 0 && currentRow < streamList->count()) {
        streamList->setCurrentRow(currentRow);
    }
}

void MultiRtmpDock::loadConfig() {
    QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QFile file(dirPath + "/multi_rtmp_pro_v2.json");
    if (!file.open(QIODevice::ReadOnly)) return;

    QJsonArray arr = QJsonDocument::fromJson(file.readAll()).array();
    for (const auto &val : arr) {
        QJsonObject obj = val.toObject();
        StreamTarget t;
        t.name = obj["name"].toString();
        t.url = obj["url"].toString();
        t.key = obj["key"].toString();
        t.customBitrate = obj["customBitrate"].toBool(false);
        t.bitrateKbps = obj["bitrateKbps"].toInt(2500);
        t.audioTrack = obj["audioTrack"].toInt(1);
        targets.append(t);
    }
}

void MultiRtmpDock::saveConfig() {
    QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(dirPath);
    QFile file(dirPath + "/multi_rtmp_pro_v2.json");
    if (!file.open(QIODevice::WriteOnly)) return;

    QJsonArray arr;
    for (const auto &t : targets) {
        QJsonObject obj;
        obj["name"] = t.name;
        obj["url"] = t.url;
        obj["key"] = t.key;
        obj["customBitrate"] = t.customBitrate;
        obj["bitrateKbps"] = t.bitrateKbps;
        obj["audioTrack"] = t.audioTrack;
        arr.append(obj);
    }
    file.write(QJsonDocument(arr).toJson());
}

void MultiRtmpDock::onFrontendEvent(enum obs_frontend_event event, void *private_data) {
    auto *dock = static_cast<MultiRtmpDock *>(private_data);
    if (!dock->syncMainCheck->isChecked()) return;

    if (event == OBS_FRONTEND_EVENT_STREAMING_STARTED) {
        dock->onStartAll();
    } else if (event == OBS_FRONTEND_EVENT_STREAMING_STOPPING) {
        dock->onStopAll();
    }
}
