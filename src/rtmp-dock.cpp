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
#include <QSaveFile>
#include <QMessageBox>
#include <obs-module.h>
#include <util/platform.h>

MultiRtmpDock::MultiRtmpDock(QWidget *parent) : QWidget(parent) {
    setupUi();
    loadConfig();
    refreshList();

    healthTimer = new QTimer(this);
    connect(healthTimer, &QTimer::timeout, this, &MultiRtmpDock::onHealthTick);
    healthTimer->start(1000);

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
        "QPushButton { border-radius: 6px; padding: 7px 10px; font-weight: 700; font-size: 12px; }"
        "QSpinBox { background-color: #131C31; border: 1px solid #334155; border-radius: 5px; padding: 5px; color: #38BDF8; font-weight: bold; }"
        "QListWidget { background-color: #131C31; border: 1px solid #1E293B; border-radius: 8px; padding: 4px; }"
        "QListWidget::item { padding: 8px; border-bottom: 1px solid #1E293B; border-radius: 4px; }"
        "QListWidget::item:selected { border: 1px solid #38BDF8; }"
    );

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(8);

    // Header
    auto *header = new QHBoxLayout();
    auto *title = new QLabel("📡 MULTI-RTMP PRO");
    title->setStyleSheet("font-size: 14px; font-weight: 800; color: #38BDF8;");
    auto *badge = new QLabel("PRO v2.2");
    badge->setStyleSheet("background-color: #064E3B; color: #34D399; border-radius: 8px; padding: 2px 8px; font-size: 10px; font-weight: 800;");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(badge);
    layout->addLayout(header);

    // Prominent Live Status Indicator Bar
    liveStatusBar = new QLabel("⚪ READY — No Active Streams");
    liveStatusBar->setAlignment(Qt::AlignCenter);
    liveStatusBar->setStyleSheet("background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 6px; padding: 6px; font-size: 12px; font-weight: 800;");
    layout->addWidget(liveStatusBar);

    alertBanner = new QLabel("");
    alertBanner->setWordWrap(true);
    alertBanner->setVisible(false);
    alertBanner->setStyleSheet("background-color: #7F1D1D; color: #FECACA; border: 1px solid #EF4444; border-radius: 6px; padding: 6px; font-weight: bold; font-size: 11px;");
    layout->addWidget(alertBanner);

    // Top Buttons: Add / Edit / Remove
    auto *topBtns = new QHBoxLayout();
    addBtn = new QPushButton("+ Add");
    addBtn->setStyleSheet("background-color: #2563EB; color: white;");
    connect(addBtn, &QPushButton::clicked, this, &MultiRtmpDock::onAddStreamPopup);

    editBtn = new QPushButton("✏️ Edit");
    editBtn->setStyleSheet("background-color: #0284C7; color: white;");
    connect(editBtn, &QPushButton::clicked, this, &MultiRtmpDock::onEditStreamPopup);

    removeBtn = new QPushButton("Remove");
    removeBtn->setStyleSheet("background-color: #334155; color: #E2E8F0;");
    connect(removeBtn, &QPushButton::clicked, this, &MultiRtmpDock::onRemoveStream);

    topBtns->addWidget(addBtn);
    topBtns->addWidget(editBtn);
    topBtns->addWidget(removeBtn);
    layout->addLayout(topBtns);

    syncMainCheck = new QCheckBox("Auto-Start / Stop with OBS Main Stream");
    syncMainCheck->setChecked(true);
    connect(syncMainCheck, &QCheckBox::toggled, this, [this](bool) { saveConfig(); });
    syncMainCheck->setStyleSheet("color: #CBD5E1; font-size: 12px;");
    layout->addWidget(syncMainCheck);

    // Stream List
    streamList = new QListWidget();
    connect(streamList, &QListWidget::currentRowChanged, this, &MultiRtmpDock::onSelectionChanged);
    connect(streamList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
        onEditStreamPopup();
    });
    layout->addWidget(streamList);

    // Quick Bitrate Bar
    auto *quickRow = new QHBoxLayout();
    auto *qLbl = new QLabel("Quick Bitrate:");
    qLbl->setStyleSheet("color: #94A3B8; font-size: 11px; font-weight: bold;");

    quickBitrateSpin = new QSpinBox();
    quickBitrateSpin->setRange(500, 15000);
    quickBitrateSpin->setValue(2500);
    quickBitrateSpin->setSingleStep(250);
    quickBitrateSpin->setSuffix(" kbps");

    quickApplyBtn = new QPushButton("Set Live");
    quickApplyBtn->setStyleSheet("background-color: #7C3AED; color: white; padding: 6px 10px;");
    connect(quickApplyBtn, &QPushButton::clicked, this, &MultiRtmpDock::onQuickBitrateApply);

    quickRow->addWidget(qLbl);
    quickRow->addWidget(quickBitrateSpin, 1);
    quickRow->addWidget(quickApplyBtn);
    layout->addLayout(quickRow);

    // Individual Start/Stop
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

    // Master Controls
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

void MultiRtmpDock::updateTopStatusBar() {
    int liveCount = 0;
    for (const auto &t : targets) {
        if (t.active) liveCount++;
    }

    if (liveCount > 0) {
        liveStatusBar->setText(QString("🟢 LIVE STREAMING (%1 Active)").arg(liveCount));
        liveStatusBar->setStyleSheet("background-color: #064E3B; color: #34D399; border: 1px solid #10B981; border-radius: 6px; padding: 6px; font-size: 12px; font-weight: 800;");
    } else {
        liveStatusBar->setText("⚪ READY — No Active Streams");
        liveStatusBar->setStyleSheet("background-color: #1E293B; color: #94A3B8; border: 1px solid #334155; border-radius: 6px; padding: 6px; font-size: 12px; font-weight: 800;");
    }
}

void MultiRtmpDock::openStreamDialog(int editIndex) {
    bool isEdit = (editIndex >= 0 && editIndex < targets.size());
    QDialog dlg(this);
    dlg.setWindowTitle(isEdit ? "Edit RTMP Stream Target" : "Add RTMP Stream Target");
    dlg.setMinimumWidth(340);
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

    if (isEdit) {
        const StreamTarget &existing = targets[editIndex];
        nameEdit->setText(existing.name);
        urlEdit->setText(existing.url);
        keyEdit->setText(existing.key);
        bitrateModeCombo->setCurrentIndex(existing.customBitrate ? 1 : 0);
        bitrateSpin->setValue(existing.bitrateKbps);
        bitrateSpin->setEnabled(existing.customBitrate);
        audioTrackCombo->setCurrentIndex(qBound(0, existing.audioTrack - 1, 5));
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
        if (isEdit) {
            bool wasActive = targets[editIndex].active;
            if (wasActive) stopTarget(editIndex, true);
            targets[editIndex].name = nameEdit->text().trimmed();
            targets[editIndex].url = urlEdit->text().trimmed();
            targets[editIndex].key = keyEdit->text().trimmed();
            targets[editIndex].customBitrate = (bitrateModeCombo->currentIndex() == 1);
            targets[editIndex].bitrateKbps = bitrateSpin->value();
            targets[editIndex].audioTrack = audioTrackCombo->currentData().toInt();
            saveConfig();
            refreshList();
            if (wasActive) startTarget(editIndex);
        } else {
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
}

void MultiRtmpDock::onAddStreamPopup() {
    openStreamDialog(-1);
}

void MultiRtmpDock::onEditStreamPopup() {
    int row = streamList->currentRow();
    if (row < 0 || row >= targets.size()) {
        QMessageBox::information(this, "Select Stream", "Please select a stream from the list first to edit.");
        return;
    }
    openStreamDialog(row);
}

void MultiRtmpDock::onSelectionChanged(int row) {
    if (row >= 0 && row < targets.size()) {
        quickBitrateSpin->setValue(targets[row].bitrateKbps);
    }
}

void MultiRtmpDock::onQuickBitrateApply() {
    int row = streamList->currentRow();
    if (row < 0 || row >= targets.size()) return;

    StreamTarget &t = targets[row];
    int newKbps = quickBitrateSpin->value();
    t.customBitrate = true;
    t.bitrateKbps = newKbps;
    saveConfig();

    if (t.active && t.customVideoEncoder) {
        obs_data_t *vSettings = obs_encoder_get_settings(t.customVideoEncoder);
        obs_data_set_int(vSettings, "bitrate", newKbps);
        obs_encoder_update(t.customVideoEncoder, vSettings);
        obs_data_release(vSettings);
    } else if (t.active) {
        stopTarget(row, false);
        startTarget(row);
    }
    refreshList();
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
    t.liveSeconds = 0;

    liveStatusBar->setText(QString("🟡 CONNECTING: %1...").arg(t.name));
    liveStatusBar->setStyleSheet("background-color: #78350F; color: #FDE68A; border: 1px solid #F59E0B; border-radius: 6px; padding: 6px; font-size: 12px; font-weight: 800;");

    QString uniqueSrvName = QString("multi_rtmp_srv_%1").arg(index);
    QString uniqueOutName = QString("multi_rtmp_out_%1").arg(index);

    obs_data_t *srvSettings = obs_data_create();
    obs_data_set_string(srvSettings, "server", t.url.toUtf8().constData());
    obs_data_set_string(srvSettings, "key", t.key.toUtf8().constData());
    t.service = obs_service_create("rtmp_custom", uniqueSrvName.toUtf8().constData(), srvSettings, nullptr);
    obs_data_release(srvSettings);

    t.output = obs_output_create("rtmp_output", uniqueOutName.toUtf8().constData(), nullptr, nullptr);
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
        obs_data_set_int(vSettings, "bitrate", t.customBitrate ? t.bitrateKbps : 3500);
        obs_data_set_string(vSettings, "rate_control", "CBR");
        obs_data_set_string(vSettings, "preset", "ultrafast");
        obs_data_set_string(vSettings, "tune", "zerolatency");
        obs_data_set_int(vSettings, "keyint_sec", 2);

        QString uniqueVEnc = QString("multi_rtmp_venc_%1").arg(index);
#ifdef __APPLE__
        t.customVideoEncoder = obs_video_encoder_create("com.apple.videotoolbox.videoencoder.ave.avc", uniqueVEnc.toUtf8().constData(), vSettings, nullptr);
        if (!t.customVideoEncoder) {
            t.customVideoEncoder = obs_video_encoder_create("obs_x264", uniqueVEnc.toUtf8().constData(), vSettings, nullptr);
        }
#else
        t.customVideoEncoder = obs_video_encoder_create("obs_x264", uniqueVEnc.toUtf8().constData(), vSettings, nullptr);
#endif
        obs_data_release(vSettings);
        obs_encoder_set_video(t.customVideoEncoder, obs_get_video());
        videoEnc = t.customVideoEncoder;
    }
    obs_output_set_video_encoder(t.output, videoEnc);

    obs_data_t *aSettings = obs_data_create();
    obs_data_set_int(aSettings, "bitrate", 128);
    size_t mixerIdx = static_cast<size_t>(qBound(0, t.audioTrack - 1, 5));
    QString uniqueAEnc = QString("multi_rtmp_aenc_%1").arg(index);
    t.customAudioEncoder = obs_audio_encoder_create("ffmpeg_aac", uniqueAEnc.toUtf8().constData(), aSettings, mixerIdx, nullptr);
    obs_data_release(aSettings);
    obs_encoder_set_audio(t.customAudioEncoder, obs_get_audio());
    obs_output_set_audio_encoder(t.output, t.customAudioEncoder, 0);

    if (obs_output_start(t.output)) {
        t.active = true;
        t.retryTicks = 0;
    } else {
        stopTarget(index, false);
        QMessageBox::warning(this, "Stream Failed", QString("Could not start '%1'. Check RTMP URL / Stream Key.").arg(t.name));
    }
    refreshList();
}

void MultiRtmpDock::stopTarget(int index, bool manualStop) {
    if (index < 0 || index >= targets.size()) return;
    StreamTarget &t = targets[index];
    if (manualStop) t.userRequestedStart = false;

    if (t.output) {
        if (manualStop) {
            obs_output_force_stop(t.output);
        } else {
            obs_output_stop(t.output);
        }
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
    t.liveSeconds = 0;
    refreshList();
}

void MultiRtmpDock::onStartSelected() {
    int row = streamList->currentRow();
    if (row < 0 || row >= targets.size()) {
        QMessageBox::information(this, "Select Stream", "Please select a stream from the list first.");
        return;
    }
    startTarget(row);
}

void MultiRtmpDock::onStopSelected() {
    int row = streamList->currentRow();
    if (row < 0 || row >= targets.size()) return;
    stopTarget(row, true);
}

void MultiRtmpDock::onStartAll() {
    if (targets.isEmpty()) {
        QMessageBox::information(this, "No Streams", "Click '+ Add' to add a stream target first.");
        return;
    }
    for (int i = 0; i < targets.size(); ++i) startTarget(i);
}

void MultiRtmpDock::onStopAll() {
    for (int i = 0; i < targets.size(); ++i) stopTarget(i, true);
}

void MultiRtmpDock::onHealthTick() {
    bool anyDropped = false;
    bool needsRefresh = false;

    for (int i = 0; i < targets.size(); ++i) {
        StreamTarget &t = targets[i];
        if (t.active && t.output) {
            if (!obs_output_active(t.output)) {
                anyDropped = true;
                stopTarget(i, false);
                needsRefresh = true;
            } else {
                t.liveSeconds++;
                needsRefresh = true;
            }
        } else if (t.userRequestedStart && !t.active) {
            anyDropped = true;
            t.retryTicks++;
            if (t.retryTicks >= 6) {
                t.retryTicks = 0;
                startTarget(i);
                needsRefresh = true;
            }
        }
    }

    if (anyDropped) {
        alertBanner->setText("⚠️ NET DROP ALERT: Reconnecting dropped stream automatically...");
        alertBanner->setVisible(true);
    } else {
        alertBanner->setVisible(false);
    }

    if (needsRefresh) refreshList();
}

void MultiRtmpDock::refreshList() {
    int currentRow = streamList->currentRow();
    streamList->clear();

    for (const auto &t : targets) {
        int hrs = t.liveSeconds / 3600;
        int mins = (t.liveSeconds % 3600) / 60;
        int secs = t.liveSeconds % 60;
        QString timerStr = QString("%1:%2:%3")
                               .arg(hrs, 2, 10, QChar('0'))
                               .arg(mins, 2, 10, QChar('0'))
                               .arg(secs, 2, 10, QChar('0'));

        QString status = t.active
                             ? QString("🟢 LIVE (%1)").arg(timerStr)
                             : (t.userRequestedStart ? "🟡 RECONNECTING..." : "⚪ STOPPED");
        QString brText = t.customBitrate ? QString("%1 kbps").arg(t.bitrateKbps) : "Same as OBS";
        QString line = QString("%1  |  %2\nBitrate: %3  •  Audio Track: %4")
                           .arg(status, t.name, brText)
                           .arg(t.audioTrack);

        auto *item = new QListWidgetItem(line);
        if (t.active) {
            item->setBackground(QColor("#064E3B"));
            item->setForeground(QColor("#ECFDF5"));
        } else if (t.userRequestedStart) {
            item->setBackground(QColor("#78350F"));
            item->setForeground(QColor("#FEF3C7"));
        }
        streamList->addItem(item);
    }

    if (currentRow >= 0 && currentRow < streamList->count()) {
        streamList->setCurrentRow(currentRow);
    } else if (streamList->count() > 0) {
        streamList->setCurrentRow(0);
    }

    updateTopStatusBar();
}

static QString getObsPluginConfigFile() {
    char *dir = obs_module_config_path("");
    if (dir) {
        os_mkdirs(dir);
        bfree(dir);
    }
    char *file = obs_module_config_path("multi_rtmp_pro_v2.json");
    if (file) {
        QString path = QString::fromUtf8(file);
        bfree(file);
        return path;
    }
    QString fallbackDir = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(fallbackDir);
    return fallbackDir + "/multi_rtmp_pro_v2.json";
}

void MultiRtmpDock::loadConfig() {
    QString cfgPath = getObsPluginConfigFile();
    QFile file(cfgPath);

    // Fallback: migrate from legacy QStandardPaths location if present
    if (!file.exists()) {
        QString legacyPath = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/multi_rtmp_pro_v2.json";
        if (QFile::exists(legacyPath)) {
            QFile::copy(legacyPath, cfgPath);
        }
    }

    if (!file.open(QIODevice::ReadOnly)) return;

    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    QJsonArray arr;
    if (doc.isObject()) {
        QJsonObject root = doc.object();
        if (root.contains("syncMain") && syncMainCheck) {
            syncMainCheck->setChecked(root["syncMain"].toBool(true));
        }
        arr = root["targets"].toArray();
    } else if (doc.isArray()) {
        arr = doc.array();
    }

    targets.clear();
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
    QString cfgPath = getObsPluginConfigFile();
    QSaveFile file(cfgPath);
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

    QJsonObject root;
    root["syncMain"] = syncMainCheck ? syncMainCheck->isChecked() : true;
    root["targets"] = arr;

    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    file.commit();
}

void MultiRtmpDock::onFrontendEvent(enum obs_frontend_event event, void *private_data) {
    auto *dock = static_cast<MultiRtmpDock *>(private_data);
    if (!dock) return;

    if (event == OBS_FRONTEND_EVENT_EXIT) {
        dock->saveConfig();
        return;
    }

    if (!dock->syncMainCheck->isChecked()) return;

    if (event == OBS_FRONTEND_EVENT_STREAMING_STARTED) {
        dock->onStartAll();
    } else if (event == OBS_FRONTEND_EVENT_STREAMING_STOPPING) {
        dock->onStopAll();
    }
}
