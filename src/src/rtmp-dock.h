#pragma once

#include <QDockWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <obs.h>

class MultiRtmpDock : public QDockWidget {
    Q_OBJECT

public:
    explicit MultiRtmpDock(QWidget *parent = nullptr);
    ~MultiRtmpDock();

private slots:
    void onAddStreamClicked();
    void onStartAllClicked();
    void onStopAllClicked();

private:
    QLineEdit *nameInput;
    QLineEdit *urlInput;
    QLineEdit *keyInput;
    QListWidget *streamList;
    QPushButton *startAllBtn;
    QPushButton *stopAllBtn;
    
    void applyStudioTheme();
};

