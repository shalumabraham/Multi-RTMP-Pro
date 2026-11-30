#include "rtmp-dock.h"
#include <QHBoxLayout>
#include <QMessageBox>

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

    QPushButton *addBtn = new QPushButton("+ Add Output Channel");
    connect(addBtn, &QPushButton::clicked, this, &MultiRtmpDock::onAddStreamClicked);

    layout->addWidget(nameInput);
    layout->addWidget(urlInput);
    layout->addWidget(keyInput);
    layout->addWidget(addBtn);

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

MultiRtmpDock::~MultiRtmpDock() {}

void MultiRtmpDock::applyStudioTheme() {
    this->setStyleSheet(
        "QWidget { background-color: #1e1e24; color: #ffffff; font-family: 'Segoe UI'; }"
        "QLineEdit { background-color: #2b2b36; border: 1px solid #3f3f4e; border-radius: 5px; padding: 6px; color: white; }"
        "QPushButton { background-color: #0078d7; border-radius: 5px; padding: 7px; font-weight: bold; }"
        "QPushButton:hover { background-color: #0086f0; }"
        "QListWidget { background-color: #25252e; border: 1px solid #3f3f4e; border-radius: 5px; }"
    );
}

void MultiRtmpDock::onAddStreamClicked() {
    if (nameInput->text().isEmpty() || urlInput->text().isEmpty() || keyInput->text().isEmpty()) {
        QMessageBox::warning(this, "Missing Info", "ദയവായി പേര്, RTMP URL, Stream Key എന്നിവ നൽകുക.");
        return;
    }
    QString itemText = QString("🟢 %1  |  %2").arg(nameInput->text(), urlInput->text());
    streamList->addItem(itemText);
    
    nameInput->clear();
    urlInput->clear();
    keyInput->clear();
}

void MultiRtmpDock::onStartAllClicked() {
    QMessageBox::information(this, "Streaming", "എല്ലാ RTMP ചാനലുകളിലേക്കും സ്ട്രീമിംഗ് ആരംഭിക്കുന്നു...");
}

void MultiRtmpDock::onStopAllClicked() {
    QMessageBox::information(this, "Stopped", "എല്ലാ സ്ട്രീമുകളും നിർത്തി.");
}

