#include "rtmp-dock.h"
#include <QHBoxLayout>
#include <QFrame>
#include <QMessageBox>
#include <QColor>
#include <obs-frontend-api.h>

MultiRtmpDock::MultiRtmpDock(QWidget *parent)
    : QDockWidget("Multi-RTMP Pro", parent) {
    
    QWidget *mainWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(mainWidget);
    layout->setSpacing(8);
    layout->setContentsMargins(10, 10, 10, 10);

    // Colorful Header Card
    QFrame *headerCard = new QFrame();
    headerCard->setObjectName("headerCard");
    QHBoxLayout *headerLayout = new QHBoxLayout(headerCard);
    headerLayout->setContentsMargins(10, 8, 10, 8);

    QLabel *header = new QLabel("📡 MULTI-RTMP PRO");
    header->setStyleSheet("font-size: 14px; font-weight: 800; color: #38bdf8; letter-spacing: 0.5px;");
    QLabel *badge = new QLabel("BROADCAST");
    badge->setStyleSheet("background-color: #0284c7; color: #ffffff; font-size: 10px; font-weight: bold; padding: 2px 6px; border-radius: 4px;");
    headerLayout->addWidget(header);
    headerLayout->addStretch();
    headerLayout->addWidget(badge);
    layout->addWidget(headerCard);

    // Network Drop Alert Banner (Hidden until net drop occurs)
    alertBanner = new QLabel("");
    alertBanner->setWordWrap(true);
    alertBanner->setVisible(false);
    alertBanner->setStyleSheet(
        "background-color: #7f1d1d; border: 1px solid #ef4444; color: #fecaca; "
        "font-weight: bold; font-size: 11px; padding: 7px; border-radius: 6px;"
    );
    layout->addWidget(alertBanner);

    // Input Fields
    nameInput = new QLineEdit();
    nameInput->setPlaceholderText("Channel Name (e.g., YouTube 2 / Facebook Live)");
    
    urlInput = new QLineEdit();
    urlInput->setPlaceholderText("RTMP Server URL (rtmp://...)");
    
    keyInput = new QLineEdit();
    keyInput->setPlaceholderText("Stream Key");
    keyInput->setEchoMode(QLineEdit::Password);

    layout->addWidget(nameInput);
    layout->addWidget(urlInput);
    layout->addWidget(keyInput);

    // Add & Remove Channel Buttons
    QHBoxLayout *actionRow = new QHBoxLayout();
    addBtn = new QPushButton("＋ Add Stream");
    addBtn->setObjectName("addBtn");
    removeBtn = new QPushButton("🗑 Remove");
    removeBtn->setObjectName("removeBtn");

    connect(addBtn, &QPushButton::clicked, this, &MultiRtmpDock::onAddStreamClicked);
    connect(removeBtn, &QPushButton::clicked, this, &MultiRtmpDock::onRemoveStreamClicked);

    actionRow->addWidget(addBtn, 2);
    actionRow->addWidget(removeBtn, 1);
    layout->addLayout(actionRow);

    // Sync with OBS Main Stream Checkbox
    syncMainCheck = new QCheckBox("🔗 Auto-Start / Stop with OBS Main Stream");
    syncMainCheck->setChecked(true);
    syncMainCheck->setStyleSheet("color: #cbd5e1; font-size: 11px; font-weight: 600; padding: 2px;");
    layout->addWidget(syncMainCheck);

    // Active Streams List
    streamList = new QListWidget();
    layout->addWidget(streamList);

    // Individual Channel Controls
    QHBoxLayout *singleCtrlLayout = new QHBoxLayout();
    startOneBtn = new QPushButton("▶ Start Selected");
    startOneBtn->setObjectName("singleStartBtn");
    stopOneBtn = new QPushButton("⏹ Stop Selected");
    stopOneBtn->setObjectName("singleStopBtn");

    connect(startOneBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStartSelectedClicked);
    connect(stopOneBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStopSelectedClicked);

    singleCtrlLayout->addWidget(startOneBtn);
    singleCtrlLayout->addWidget(stopOneBtn);
    layout->addLayout(singleCtrlLayout);

    // Master Controls
    QHBoxLayout *btnLayout = new QHBoxLayout();
    startAllBtn = new QPushButton("🚀 START ALL");
    startAllBtn->setObjectName("startAllBtn");
    stopAllBtn = new QPushButton("🛑 STOP ALL");
    stopAllBtn->setObjectName("stopAllBtn");

    connect(startAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStartAllClicked);
    connect(stopAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStopAllClicked);

    btnLayout->addWidget(startAllBtn);
    btnLayout->addWidget(stopAllBtn);
    layout->addLayout(btnLayout);

    // Developer Branding Footer
    QLabel *footer = new QLabel("✨ Developed by Shalu Mathew Abraham");
    footer->setStyleSheet("font-size: 11px; font-weight: 600; color: #94a3b8; margin-top: 4px;");
    footer->setAlignment(Qt::AlignRight);
    layout->addWidget(footer);

    setWidget(mainWidget);
    applyColorfulStudioTheme();

    // Network & Stream Status Monitor Timer (runs every 1 second)
    monitorTimer = new QTimer(this);
    connect(monitorTimer, &QTimer::timeout, this, &MultiRtmpDock::onMonitorTick);
    monitorTimer->start(1000);
}

MultiRtmpDock::~MultiRtmpDock() {
    monitorTimer->stop();
    onStopAllClicked();
}

void MultiRtmpDock::applyColorfulStudioTheme() {
    this->setStyleSheet(
        "QWidget { background-color: #0f172a; color: #f8fafc; font-family: 'Segoe UI', sans-serif; }"
        "QFrame#headerCard { background-color: #1e293b; border: 1px solid #334155; border-radius: 8px; }"
        "QLineEdit { background-color: #1e293b; border: 1px solid #334155; border-radius: 6px; padding: 7px; color: #f8fafc; }"
        "QLineEdit:focus { border: 1px solid #38bdf8; }"
        "QListWidget { background-color: #1e293b; border: 1px solid #334155; border-radius: 8px; padding: 4px; font-size: 12px; }"
        "QListWidget::item { padding: 7px; border-radius: 5px; margin-bottom: 3px; background-color: #0f172a; }"
        "QListWidget::item:selected { border: 1px solid #38bdf8; background-color: #172554; }"
        "QPushButton { border-radius: 6px; padding: 7px; font-weight: bold; color: white; border: none; }"
        "QPushButton#addBtn { background-color: #0284c7; }"
        "QPushButton#addBtn:hover { background-color: #0369a1; }"
        "QPushButton#removeBtn { background-color: #475569; }"
        "QPushButton#removeBtn:hover { background-color: #334155; }"
        "QPushButton#singleStartBtn { background-color: #0d9488; font-size: 11px; }"
        "QPushButton#singleStartBtn:hover { background-color: #0f766e; }"
        "QPushButton#singleStopBtn { background-color: #b45309; font-size: 11px; }"
        "QPushButton#singleStopBtn:hover { background-color: #92400e; }"
        "QPushButton#startAllBtn { background-color: #16a34a; padding: 9px; font-size: 12px; }"
        "QPushButton#startAllBtn:hover { background-color: #15803d; }"
        "QPushButton#stopAllBtn { background-color: #dc2626; padding: 9px; font-size: 12px; }"
        "QPushButton#stopAllBtn:hover { background-color: #b91c1c; }"
    );
}

void MultiRtmpDock::ensureEncoders() {
    if (!videoEncoder) {
        obs_data_t *vSettings = obs_data_create();
        obs_data_set_int(vSettings, "bitrate", 4500);
        obs_data_set_string(vSettings, "rate_control", "CBR");
        obs_data_set_string(vSettings, "preset", "veryfast");
        videoEncoder = obs_video_encoder_create("obs_x264", "multi_rtmp_video", vSettings, nullptr);
        obs_data_release(vSettings);
        obs_encoder_set_video(videoEncoder, obs_get_video());
    }

    if (!audioEncoder) {
        obs_data_t *aSettings = obs_data_create();
        obs_data_set_int(aSettings, "bitrate", 160);
        audioEncoder = obs_audio_encoder_create("ffmpeg_aac", "multi_rtmp_audio", aSettings, 0, nullptr);
        obs_data_release(aSettings);
        obs_encoder_set_audio(audioEncoder, obs_get_audio());
    }
}

void MultiRtmpDock::releaseEncodersIfIdle() {
    for (const auto &t : targets) {
        if (t.shouldBeRunning) return;
    }
    if (videoEncoder) {
        obs_encoder_release(videoEncoder);
        videoEncoder = nullptr;
    }
    if (audioEncoder) {
        obs_encoder_release(audioEncoder);
        audioEncoder = nullptr;
    }
}

void MultiRtmpDock::updateListDisplay() {
    int currentRow = streamList->currentRow();
    streamList->clear();

    QStringList droppedNames;
    QStringList reconnectingNames;

    for (const auto &t : targets) {
        QString statusBadge;
        QColor textColor("#e2e8f0");

        if (t.state == StreamState::Live) {
            statusBadge = "🔴 LIVE";
            textColor = QColor("#4ade80");
        } else if (t.state == StreamState::Reconnecting) {
            statusBadge = "🟡 RECONNECTING...";
            textColor = QColor("#facc15");
            reconnectingNames.append(t.name);
        } else if (t.state == StreamState::Disconnected) {
            statusBadge = "❌ NET DROP";
            textColor = QColor("#f87171");
            droppedNames.append(t.name);
        } else {
            statusBadge = "⚪ READY";
            textColor = QColor("#94a3b8");
        }

        QListWidgetItem *item = new QListWidgetItem(QString("%1  |  %2").arg(statusBadge, t.name));
        item->setForeground(textColor);
        streamList->addItem(item);
    }

    if (currentRow >= 0 && currentRow < streamList->count()) {
        streamList->setCurrentRow(currentRow);
    }

    // Update Network Drop Alert Banner
    if (!droppedNames.isEmpty()) {
        alertBanner->setText(QString("⚠️ NETWORK DROP: %1 disconnected! Auto-retrying...").arg(droppedNames.join(", ")));
        alertBanner->setStyleSheet("background-color: #7f1d1d; border: 1px solid #ef4444; color: #fecaca; font-weight: bold; font-size: 11px; padding: 7px; border-radius: 6px;");
        alertBanner->setVisible(true);
    } else if (!reconnectingNames.isEmpty()) {
        alertBanner->setText(QString("⏳ UNSTABLE NET: Reconnecting %1...").arg(reconnectingNames.join(", ")));
        alertBanner->setStyleSheet("background-color: #713f12; border: 1px solid #eab308; color: #fef08a; font-weight: bold; font-size: 11px; padding: 7px; border-radius: 6px;");
        alertBanner->setVisible(true);
    } else {
        alertBanner->setVisible(false);
    }
}

void MultiRtmpDock::onAddStreamClicked() {
    if (nameInput->text().isEmpty() || urlInput->text().isEmpty() || keyInput->text().isEmpty()) {
        QMessageBox::warning(this, "Missing Info", "ദയവായി Channel Name, RTMP URL, Stream Key എന്നിവ നൽകുക.");
        return;
    }

    RtmpTarget target;
    target.name = nameInput->text().trimmed();
    target.url = urlInput->text().trimmed();
    target.key = keyInput->text().trimmed();
    targets.append(target);

    updateListDisplay();
    nameInput->clear();
    urlInput->clear();
    keyInput->clear();
}

void MultiRtmpDock::onRemoveStreamClicked() {
    int row = streamList->currentRow();
    if (row >= 0 && row < targets.size()) {
        stopTargetStream(targets[row]);
        targets.removeAt(row);
        releaseEncodersIfIdle();
        updateListDisplay();
    }
}

bool MultiRtmpDock::startTargetStream(RtmpTarget &target) {
    ensureEncoders();
    target.shouldBeRunning = true;

    if (target.output && obs_output_active(target.output)) {
        target.state = StreamState::Live;
        return true;
    }

    if (target.output) {
        obs_output_release(target.output);
        target.output = nullptr;
    }
    if (target.service) {
        obs_service_release(target.service);
        target.service = nullptr;
    }

    obs_data_t *serviceSettings = obs_data_create();
    obs_data_set_string(serviceSettings, "server", target.url.toUtf8().constData());
    obs_data_set_string(serviceSettings, "key", target.key.toUtf8().constData());

    target.service = obs_service_create("rtmp_custom", target.name.toUtf8().constData(), serviceSettings, nullptr);
    obs_data_release(serviceSettings);

    if (!target.service) {
        target.state = StreamState::Disconnected;
        return false;
    }

    target.output = obs_output_create("rtmp_output", target.name.toUtf8().constData(), nullptr, nullptr);
    if (!target.output) {
        obs_service_release(target.service);
        target.service = nullptr;
        target.state = StreamState::Disconnected;
        return false;
    }

    obs_output_set_reconnect_settings(target.output, 20, 3);
    obs_output_set_service(target.output, target.service);
    obs_output_set_video_encoder(target.output, videoEncoder);
    obs_output_set_audio_encoder(target.output, audioEncoder, 0);

    if (obs_output_start(target.output)) {
        target.state = StreamState::Live;
        return true;
    }

    target.state = StreamState::Disconnected;
    return false;
}

void MultiRtmpDock::stopTargetStream(RtmpTarget &target) {
    target.shouldBeRunning = false;
    if (target.output) {
        obs_output_stop(target.output);
        obs_output_release(target.output);
        target.output = nullptr;
    }
    if (target.service) {
        obs_service_release(target.service);
        target.service = nullptr;
    }
    target.state = StreamState::Ready;
}

void MultiRtmpDock::onStartSelectedClicked() {
    int row = streamList->currentRow();
    if (row >= 0 && row < targets.size()) {
        startTargetStream(targets[row]);
        updateListDisplay();
    }
}

void MultiRtmpDock::onStopSelectedClicked() {
    int row = streamList->currentRow();
    if (row >= 0 && row < targets.size()) {
        stopTargetStream(targets[row]);
        releaseEncodersIfIdle();
        updateListDisplay();
    }
}

void MultiRtmpDock::onStartAllClicked() {
    if (targets.isEmpty()) return;
    for (auto &target : targets) {
        startTargetStream(target);
    }
    updateListDisplay();
}

void MultiRtmpDock::onStopAllClicked() {
    for (auto &target : targets) {
        stopTargetStream(target);
    }
    releaseEncodersIfIdle();
    updateListDisplay();
}

void MultiRtmpDock::onMonitorTick() {
    // 1. Check OBS Main Stream Sync
    bool mainStreaming = obs_frontend_streaming_active();
    if (syncMainCheck->isChecked() && !targets.isEmpty()) {
        if (mainStreaming && !lastMainStreamingState) {
            onStartAllClicked();
        } else if (!mainStreaming && lastMainStreamingState) {
            onStopAllClicked();
        }
    }
    lastMainStreamingState = mainStreaming;

    // 2. Monitor each channel for Network Drop & Auto-Reconnect
    bool stateChanged = false;
    for (auto &target : targets) {
        if (!target.shouldBeRunning) continue;

        StreamState newState = target.state;
        if (target.output && obs_output_reconnecting(target.output)) {
            newState = StreamState::Reconnecting;
        } else if (target.output && obs_output_active(target.output)) {
            newState = StreamState::Live;
        } else {
            newState = StreamState::Disconnected;
            // Auto-restart stream if dropped completely
            startTargetStream(target);
        }

        if (newState != target.state) {
            target.state = newState;
            stateChanged = true;
        }
    }

    if (stateChanged) {
        updateListDisplay();
    }
}
