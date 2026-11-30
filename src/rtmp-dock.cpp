#include "rtmp-dock.h"
#include <QHBoxLayout>
#include <QMessageBox>
#include <obs-frontend-api.h>

MultiRtmpDock::MultiRtmpDock(QWidget *parent)
    : QDockWidget("Multi-RTMP Pro", parent) {
    
    QWidget *mainWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(mainWidget);

    // Header Branding
    QLabel *header = new QLabel("📡 Multi-RTMP Stream Manager");
    header->setStyleSheet("font-size: 15px; font-weight: bold; color: #00d2ff;");
    layout->addWidget(header);

    // Input Fields
    nameInput = new QLineEdit();
    nameInput->setPlaceholderText("Platform Name (e.g., YouTube Main / Facebook)");
    
    urlInput = new QLineEdit();
    urlInput->setPlaceholderText("RTMP Server URL (rtmp://...)");
    
    keyInput = new QLineEdit();
    keyInput->setPlaceholderText("Stream Key");
    keyInput->setEchoMode(QLineEdit::Password);

    QHBoxLayout *actionRow = new QHBoxLayout();
    addBtn = new QPushButton("+ Add Channel");
    removeBtn = new QPushButton("🗑 Remove");
    removeBtn->setStyleSheet("background-color: #444452;");

    connect(addBtn, &QPushButton::clicked, this, &MultiRtmpDock::onAddStreamClicked);
    connect(removeBtn, &QPushButton::clicked, this, &MultiRtmpDock::onRemoveStreamClicked);

    actionRow->addWidget(addBtn);
    actionRow->addWidget(removeBtn);

    layout->addWidget(nameInput);
    layout->addWidget(urlInput);
    layout->addWidget(keyInput);
    layout->addLayout(actionRow);

    // Active Streams List
    streamList = new QListWidget();
    layout->addWidget(streamList);

    // Master Controls
    QHBoxLayout *btnLayout = new QHBoxLayout();
    startAllBtn = new QPushButton("▶ Start All");
    stopAllBtn = new QPushButton("⏹ Stop All");
    
    startAllBtn->setStyleSheet("background-color: #28a745; color: white; font-weight: bold; padding: 8px;");
    stopAllBtn->setStyleSheet("background-color: #dc3545; color: white; font-weight: bold; padding: 8px;");

    connect(startAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStartAllClicked);
    connect(stopAllBtn, &QPushButton::clicked, this, &MultiRtmpDock::onStopAllClicked);

    btnLayout->addWidget(startAllBtn);
    btnLayout->addWidget(stopAllBtn);
    layout->addLayout(btnLayout);

    // Footer Credit
    QLabel *footer = new QLabel("Developed by Shalu Mathew Abraham");
    footer->setStyleSheet("font-size: 11px; color: #888888; margin-top: 6px;");
    footer->setAlignment(Qt::AlignRight);
    layout->addWidget(footer);

    setWidget(mainWidget);
    applyStudioTheme();
}

MultiRtmpDock::~MultiRtmpDock() {
    onStopAllClicked();
}

void MultiRtmpDock::applyStudioTheme() {
    this->setStyleSheet(
        "QWidget { background-color: #1e1e24; color: #ffffff; font-family: 'Segoe UI'; }"
        "QLineEdit { background-color: #2b2b36; border: 1px solid #3f3f4e; border-radius: 5px; padding: 6px; color: white; }"
        "QPushButton { background-color: #0078d7; border-radius: 5px; padding: 7px; font-weight: bold; }"
        "QPushButton:hover { background-color: #0086f0; }"
        "QListWidget { background-color: #25252e; border: 1px solid #3f3f4e; border-radius: 5px; padding: 4px; }"
    );
}

void MultiRtmpDock::updateListDisplay() {
    streamList->clear();
    for (const auto &t : targets) {
        QString statusIcon = t.active ? "🔴 LIVE" : "⚪ READY";
        streamList->addItem(QString("%1  |  %2 (%3)").arg(statusIcon, t.name, t.url));
    }
}

void MultiRtmpDock::onAddStreamClicked() {
    if (nameInput->text().isEmpty() || urlInput->text().isEmpty() || keyInput->text().isEmpty()) {
        QMessageBox::warning(this, "Missing Info", "ദയവായി പേര്, RTMP URL, Stream Key എന്നിവ നൽകുക.");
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
        updateListDisplay();
    }
}

bool MultiRtmpDock::startTargetStream(RtmpTarget &target) {
    if (target.active) return true;

    obs_data_t *serviceSettings = obs_data_create();
    obs_data_set_string(serviceSettings, "server", target.url.toUtf8().constData());
    obs_data_set_string(serviceSettings, "key", target.key.toUtf8().constData());

    target.service = obs_service_create("rtmp_custom", target.name.toUtf8().constData(), serviceSettings, nullptr);
    obs_data_release(serviceSettings);

    if (!target.service) return false;

    target.output = obs_output_create("rtmp_output", target.name.toUtf8().constData(), nullptr, nullptr);
    if (!target.output) {
        obs_service_release(target.service);
        target.service = nullptr;
        return false;
    }

    obs_output_set_service(target.output, target.service);
    obs_output_set_video_encoder(target.output, videoEncoder);
    obs_output_set_audio_encoder(target.output, audioEncoder, 0);

    if (obs_output_start(target.output)) {
        target.active = true;
        return true;
    }

    obs_output_release(target.output);
    obs_service_release(target.service);
    target.output = nullptr;
    target.service = nullptr;
    return false;
}

void MultiRtmpDock::stopTargetStream(RtmpTarget &target) {
    if (target.output) {
        obs_output_stop(target.output);
        obs_output_release(target.output);
        target.output = nullptr;
    }
    if (target.service) {
        obs_service_release(target.service);
        target.service = nullptr;
    }
    target.active = false;
}

void MultiRtmpDock::onStartAllClicked() {
    if (targets.isEmpty()) {
        QMessageBox::warning(this, "No Channels", "ആദ്യം ഒന്നെങ്കിലും RTMP ചാനൽ ചേർക്കുക.");
        return;
    }

    // Create shared x264 video & AAC audio encoders for lightweight multi-streaming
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

    for (auto &target : targets) {
        startTargetStream(target);
    }
    updateListDisplay();
}

void MultiRtmpDock::onStopAllClicked() {
    for (auto &target : targets) {
        stopTargetStream(target);
    }
    if (videoEncoder) {
        obs_encoder_release(videoEncoder);
        videoEncoder = nullptr;
    }
    if (audioEncoder) {
        obs_encoder_release(audioEncoder);
        audioEncoder = nullptr;
    }
    updateListDisplay();
}


