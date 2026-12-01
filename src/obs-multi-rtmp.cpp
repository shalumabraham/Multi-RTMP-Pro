#include "pch.h"

#include <list>
#include <regex>
#include <filesystem>
#include <unordered_map>

#include <QLineEdit>
#include <QFrame>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QListWidget>
#include <QScrollArea>
#include <QMessageBox>
#include <QMainWindow>
#include <QThread>

#include "push-widget.h"
#include "edit-targets-dialog.h"
#include "plugin-support.h"
#include "output-config.h"

#ifdef _WIN32
#include <Windows.h>
#endif

#define ConfigSection "obs-multi-rtmp"

static class GlobalServiceImpl : public GlobalService
{
public:
    bool RunInUIThread(std::function<void()> task) override {
        if (uiThread_ == nullptr)
            return false;
        QMetaObject::invokeMethod(uiThread_, [func = std::move(task)]() {
            func();
        });
        return true;
    }

    QThread* uiThread_ = nullptr;
} s_service;

GlobalService& GetGlobalService() {
    return s_service;
}

class OutputsListWidget : public QListWidget
{
public:
    using QListWidget::QListWidget;

    QSize sizeHint() const override
    {
        QSize hint = QListWidget::sizeHint();
        hint.setHeight((std::max)(ContentHeight(), 60));
        return hint;
    }

    QSize minimumSizeHint() const override
    {
        return sizeHint();
    }

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::LayoutRequest && RefreshItemSizeHints())
            updateGeometry();
        return QListWidget::eventFilter(obj, event);
    }

    bool event(QEvent *event) override
    {
        const bool handled = QListWidget::event(event);
        switch (event->type()) {
        case QEvent::FontChange:
        case QEvent::LayoutRequest:
        case QEvent::PolishRequest:
        case QEvent::Show:
        case QEvent::StyleChange:
            if (RefreshItemSizeHints())
                updateGeometry();
            break;
        default:
            break;
        }
        return handled;
    }

private:
    bool RefreshItemSizeHints()
    {
        bool changed = false;
        for (int i = 0; i < count(); ++i) {
            auto item = this->item(i);
            auto widget = itemWidget(item);
            if (!item || !widget)
                continue;
            auto hint = widget->sizeHint();
            if (item->sizeHint() != hint) {
                item->setSizeHint(hint);
                changed = true;
            }
        }
        return changed;
    }

    int ContentHeight() const
    {
        auto *widget = const_cast<OutputsListWidget *>(this);
        widget->doItemsLayout();
        int totalHeight = frameWidth() * 2;
        const int itemCount = count();
        for (int i = 0; i < itemCount; ++i) {
            totalHeight += sizeHintForRow(i);
        }
        if (itemCount > 1) {
            totalHeight += (itemCount - 1) * spacing();
        }
        return (std::max)(totalHeight, frameWidth() * 2);
    }
};

class PushWidgetItemContainer : public QWidget
{
    PushWidget* pushWidget_ = nullptr;

public:
    explicit PushWidgetItemContainer(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 2, 0, 2);
        layout->setSpacing(0);
    }

    void SetPushWidget(PushWidget* pushWidget)
    {
        pushWidget_ = pushWidget;
        pushWidget_->setParent(this);
        layout()->addWidget(pushWidget_);
    }

    PushWidget* GetPushWidget() const
    {
        return pushWidget_;
    }

    QSize sizeHint() const override
    {
        return pushWidget_ ? pushWidget_->sizeHint() + QSize(0, 4) : QWidget::sizeHint();
    }

    QSize minimumSizeHint() const override
    {
        return pushWidget_ ? pushWidget_->minimumSizeHint() + QSize(0, 4) : QWidget::minimumSizeHint();
    }
};

class MultiOutputWidget : public QWidget
{
    QLineEdit* nameInput_ = nullptr;
    QLineEdit* urlInput_ = nullptr;
    QLineEdit* keyInput_ = nullptr;
    QCheckBox* autoSyncCb_ = nullptr;

public:
    MultiOutputWidget(QWidget* parent = 0)
        : QWidget(parent)
    {
        setWindowTitle("Multi-RTMP Pro");

        container_ = new QWidget(&scroll_);
        container_->setObjectName("pro-dock-container");
        container_->setStyleSheet(
            "QWidget#pro-dock-container { background-color: #131c2e; color: #f0f4f8; }"
            "QLineEdit { background-color: #1c2841; color: #ffffff; border: 1px solid #2d3f63; border-radius: 6px; padding: 7px 10px; font-size: 12px; }"
            "QLineEdit:focus { border: 1px solid #00a8ff; }"
            "QCheckBox { color: #e2e8f0; font-size: 12px; font-weight: 600; spacing: 6px; }"
            "QPushButton#btn-add { background-color: #0099ff; color: #ffffff; border: none; border-radius: 6px; padding: 8px 12px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-add:hover { background-color: #0080d6; }"
            "QPushButton#btn-remove { background-color: #334155; color: #cbd5e1; border: 1px solid #475569; border-radius: 6px; padding: 8px 10px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-remove:hover { background-color: #475569; color: #ffffff; }"
            "QPushButton#btn-edit-adv { background-color: #1e293b; color: #38bdf8; border: 1px solid #334155; border-radius: 6px; padding: 6px 10px; font-weight: 600; font-size: 11px; }"
            "QPushButton#btn-edit-adv:hover { background-color: #273549; }"
            "QPushButton#btn-start-sel { background-color: #10b981; color: #ffffff; border: none; border-radius: 6px; padding: 8px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-start-sel:hover { background-color: #059669; }"
            "QPushButton#btn-stop-sel { background-color: #f97316; color: #ffffff; border: none; border-radius: 6px; padding: 8px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-stop-sel:hover { background-color: #ea580c; }"
            "QPushButton#btn-start-all { background-color: #16a34a; color: #ffffff; border: none; border-radius: 6px; padding: 9px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-start-all:hover { background-color: #15803d; }"
            "QPushButton#btn-stop-all { background-color: #dc2626; color: #ffffff; border: none; border-radius: 6px; padding: 9px; font-weight: bold; font-size: 12px; }"
            "QPushButton#btn-stop-all:hover { background-color: #b91c1c; }"
        );

        layout_ = new QVBoxLayout(container_);
        layout_->setContentsMargins(10, 10, 10, 10);
        layout_->setSpacing(8);
        layout_->setAlignment(Qt::AlignmentFlag::AlignTop);

        // Top Header Banner: MULTI-RTMP PRO + BROADCAST badge
        auto headerFrame = new QFrame(container_);
        headerFrame->setStyleSheet("background-color: #19243a; border: 1px solid #283858; border-radius: 7px;");
        auto headerLayout = new QHBoxLayout(headerFrame);
        headerLayout->setContentsMargins(10, 6, 10, 6);
        auto brandTitle = new QLabel(u8"📡 MULTI-RTMP PRO", headerFrame);
        brandTitle->setStyleSheet("color: #38bdf8; font-weight: 800; font-size: 13px; letter-spacing: 0.5px; border: none;");
        auto badge = new QLabel(u8"BROADCAST", headerFrame);
        badge->setStyleSheet("background-color: #0284c7; color: #ffffff; font-weight: 800; font-size: 10px; padding: 3px 7px; border-radius: 4px; border: none;");
        headerLayout->addWidget(brandTitle);
        headerLayout->addStretch(1);
        headerLayout->addWidget(badge);
        layout_->addWidget(headerFrame);

        // Quick Add / Update Target Inputs directly on Dock
        nameInput_ = new QLineEdit(container_);
        nameInput_->setPlaceholderText("Channel Name (e.g., YouTube / Facebook...)");
        layout_->addWidget(nameInput_);

        urlInput_ = new QLineEdit(container_);
        urlInput_->setPlaceholderText("RTMP Server URL (rtmp://...)");
        layout_->addWidget(urlInput_);

        keyInput_ = new QLineEdit(container_);
        keyInput_->setPlaceholderText("Stream Key");
        keyInput_->setEchoMode(QLineEdit::PasswordEchoOnEdit);
        layout_->addWidget(keyInput_);

        // Action row: + Add / Update Stream | Remove
        auto addRow = new QWidget(container_);
        auto addRowLayout = new QHBoxLayout(addRow);
        addRowLayout->setContentsMargins(0, 0, 0, 0);
        addRowLayout->setSpacing(6);

        auto addBtn = new QPushButton(u8"+ Add / Update Stream", addRow);
        addBtn->setObjectName("btn-add");
        auto removeBtn = new QPushButton(u8"🗑 Remove", addRow);
        removeBtn->setObjectName("btn-remove");

        addRowLayout->addWidget(addBtn, 2);
        addRowLayout->addWidget(removeBtn, 1);
        layout_->addWidget(addRow);

        QObject::connect(addBtn, &QPushButton::clicked, [this]() {
            QuickAddOrUpdateTarget();
        });
        QObject::connect(removeBtn, &QPushButton::clicked, [this]() {
            RemoveSelectedTarget();
        });

        // Auto-Start / Stop Checkbox + Advanced Edit Targets button
        auto syncRow = new QWidget(container_);
        auto syncLayout = new QHBoxLayout(syncRow);
        syncLayout->setContentsMargins(0, 2, 0, 2);
        autoSyncCb_ = new QCheckBox(u8"🔗 Auto-Start / Stop with OBS Main Stream", syncRow);
        syncLayout->addWidget(autoSyncCb_);
        syncLayout->addStretch(1);

        auto editTargetsButton = new QPushButton(u8"⚙ Advanced", syncRow);
        editTargetsButton->setObjectName("btn-edit-adv");
        editTargetsButton->setToolTip("Open full encoder & target settings");
        syncLayout->addWidget(editTargetsButton);
        layout_->addWidget(syncRow);

        QObject::connect(autoSyncCb_, &QCheckBox::clicked, [this](bool checked) {
            for (auto& t : GlobalMultiOutputConfig().targets) {
                t->syncStart = checked;
                t->syncStop = checked;
            }
            SaveMultiOutputConfig();
        });

        QObject::connect(editTargetsButton, &QPushButton::clicked, [this]() {
            auto& global = GlobalMultiOutputConfig();
            GlobalEditSnapshot snapshot;
            for (auto widget : GetAllPushWidgets()) {
                if (!widget->IsBusy())
                    continue;
                auto targetId = widget->GetTargetId();
                snapshot.activeTargetIds.insert(targetId);
                auto target = global.FindTarget(targetId);
                if (!target)
                    continue;
                if (target->videoConfig && global.FindVideoConfig(*target->videoConfig))
                    snapshot.activeVideoConfigIds.insert(*target->videoConfig);
                if (target->audioConfig && global.FindAudioConfig(*target->audioConfig))
                    snapshot.activeAudioConfigIds.insert(*target->audioConfig);
            }

            auto result = showEditTargetsDialog(SerializeMultiOutputConfig(global), snapshot, this);
            if (!result.has_value())
                return;
            auto edited = DeserializeMultiOutputConfig(*result);
            if (!edited.has_value())
                return;
            ApplyEditedConfig(std::move(*edited));
        });

        // Targets List Box
        outputsContainer_ = new OutputsListWidget(container_);
        stagingContainer_ = new QWidget(this);
        stagingContainer_->hide();
        outputsContainer_->setDragDropMode(QAbstractItemView::InternalMove);
        outputsContainer_->setSelectionMode(QAbstractItemView::SingleSelection);
        outputsContainer_->setDropIndicatorShown(true);
        outputsContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
        outputsContainer_->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
        outputsContainer_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        outputsContainer_->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        outputsContainer_->setStyleSheet(
            "QListWidget {"
            "   padding: 4px;"
            "   margin: 0px;"
            "   border: 1px solid #283858;"
            "   border-radius: 7px;"
            "   background: #172236;"
            "}"
            "QListWidget::item:selected, QListWidget::item:active {"
            "   border: 1px solid #38bdf8;"
            "   border-radius: 6px;"
            "   background: rgba(56, 189, 248, 0.12);"
            "}"
            "QListWidget::item:hover {"
            "   background: rgba(127, 127, 127, 0.08);"
            "}"
        );

        // When user clicks a target in list, populate Name, URL & Key above for easy one-click key updates
        QObject::connect(outputsContainer_, &QListWidget::itemClicked, [this](QListWidgetItem* item) {
            if (!item) return;
            auto id = item->data(Qt::UserRole).toString().toStdString();
            auto target = GlobalMultiOutputConfig().FindTarget(id);
            if (target) {
                nameInput_->setText(QString::fromUtf8(target->name));
                urlInput_->setText(QString::fromUtf8(target->serviceParam.value("server", "")));
                keyInput_->setText(QString::fromUtf8(target->serviceParam.value("key", "")));
            }
        });

        LoadConfig();
        connect(outputsContainer_->model(), &QAbstractItemModel::rowsMoved, this, &MultiOutputWidget::OnOutputMoved);
        layout_->addWidget(outputsContainer_);

        // Selected Controls: Start Selected | Stop Selected
        auto selBtnRow = new QWidget(container_);
        auto selBtnLayout = new QHBoxLayout(selBtnRow);
        selBtnLayout->setContentsMargins(0, 2, 0, 0);
        selBtnLayout->setSpacing(6);
        auto startSelBtn = new QPushButton(u8"▶ Start Selected", selBtnRow);
        startSelBtn->setObjectName("btn-start-sel");
        auto stopSelBtn = new QPushButton(u8"■ Stop Selected", selBtnRow);
        stopSelBtn->setObjectName("btn-stop-sel");
        selBtnLayout->addWidget(startSelBtn);
        selBtnLayout->addWidget(stopSelBtn);
        layout_->addWidget(selBtnRow);

        QObject::connect(startSelBtn, &QPushButton::clicked, [this]() {
            auto item = outputsContainer_->currentItem();
            if (!item) return;
            auto container = dynamic_cast<PushWidgetItemContainer*>(outputsContainer_->itemWidget(item));
            if (container && container->GetPushWidget())
                container->GetPushWidget()->StartStreaming();
        });
        QObject::connect(stopSelBtn, &QPushButton::clicked, [this]() {
            auto item = outputsContainer_->currentItem();
            if (!item) return;
            auto container = dynamic_cast<PushWidgetItemContainer*>(outputsContainer_->itemWidget(item));
            if (container && container->GetPushWidget())
                container->GetPushWidget()->StopStreaming();
        });

        // Global Controls: START ALL | STOP ALL
        auto allBtnContainer = new QWidget(container_);
        auto allBtnLayout = new QHBoxLayout(allBtnContainer);
        allBtnLayout->setContentsMargins(0, 0, 0, 2);
        allBtnLayout->setSpacing(6);
        auto startAllButton = new QPushButton(u8"🚀 START ALL", allBtnContainer);
        startAllButton->setObjectName("btn-start-all");
        auto stopAllButton = new QPushButton(u8"🛑 STOP ALL", allBtnContainer);
        stopAllButton->setObjectName("btn-stop-all");
        allBtnLayout->addWidget(startAllButton);
        allBtnLayout->addWidget(stopAllButton);
        layout_->addWidget(allBtnContainer);

        QObject::connect(startAllButton, &QPushButton::clicked, [this]() {
            for (auto x : GetAllPushWidgets())
                x->StartStreaming();
        });
        QObject::connect(stopAllButton, &QPushButton::clicked, [this]() {
            for (auto x : GetAllPushWidgets())
                x->StopStreaming();
        });

        // Custom Branding Footer: Developed by Shalu Mathew Abraham
        auto footerLabel = new QLabel(
            u8"<div align='center'><a href=\"https://www.instagram.com/shalumabraham/\" style=\"color:#cbd5e1; text-decoration:none; font-weight:600; font-size:12px;\">✨ Developed by Shalu Mathew Abraham</a></div>",
            container_
        );
        footerLabel->setTextFormat(Qt::RichText);
        footerLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
        footerLabel->setOpenExternalLinks(true);
        layout_->addWidget(footerLabel);

        scroll_.setWidgetResizable(true);
        scroll_.setWidget(container_);
        scroll_.setFrameShape(QFrame::NoFrame);

        auto fullLayout = new QGridLayout(this);
        fullLayout->setContentsMargins(0, 0, 0, 0);
        fullLayout->setRowStretch(0, 1);
        fullLayout->setColumnStretch(0, 1);
        fullLayout->addWidget(&scroll_, 0, 0);
    }

    void QuickAddOrUpdateTarget()
    {
        auto name = nameInput_->text().trimmed().toStdString();
        auto url = urlInput_->text().trimmed().toStdString();
        auto key = keyInput_->text().trimmed().toStdString();

        if (name.empty() || url.empty()) {
            QMessageBox::warning(this, "Multi-RTMP Pro", "Please enter both Channel Name and RTMP Server URL.");
            return;
        }

        auto& global = GlobalMultiOutputConfig();
        OutputTargetConfigPtr existingTarget = nullptr;

        // Check if a target with same name already exists -> update its URL & Stream Key directly
        for (auto& t : global.targets) {
            if (t->name == name) {
                existingTarget = t;
                break;
            }
        }

        if (existingTarget) {
            existingTarget->serviceParam["server"] = url;
            existingTarget->serviceParam["key"] = key;
            existingTarget->syncStart = autoSyncCb_->isChecked();
            existingTarget->syncStop = autoSyncCb_->isChecked();
            SaveMultiOutputConfig();
            GlobalConfigUpdateContext ctx;
            for (auto w : GetAllPushWidgets()) {
                if (w->GetTargetId() == existingTarget->id)
                    w->UpdateConfig(global, ctx);
            }
            QMessageBox::information(this, "Multi-RTMP Pro", QString("Updated '%1' URL & Stream Key!").arg(QString::fromStdString(name)));
        } else {
            auto newTarget = std::make_shared<OutputTargetConfig>();
            newTarget->id = global.GenerateId();
            newTarget->name = name;
            newTarget->protocol = "RTMP";
            newTarget->enabled = true;
            newTarget->syncStart = autoSyncCb_->isChecked();
            newTarget->syncStop = autoSyncCb_->isChecked();
            newTarget->serviceParam = nlohmann::json::object();
            newTarget->serviceParam["server"] = url;
            newTarget->serviceParam["key"] = key;
            newTarget->outputParam = nlohmann::json::object();

            // Create a dedicated video encoder config so bitrate can be adjusted directly on dock
            auto vcfg = std::make_shared<VideoEncoderConfig>();
            vcfg->id = global.GenerateId();
            vcfg->encoderId = "obs_x264";
            vcfg->encoderParams = nlohmann::json::object();
            vcfg->encoderParams["bitrate"] = 3500;
            global.videoConfig.push_back(vcfg);
            newTarget->videoConfig = vcfg->id;

            global.targets.push_back(newTarget);
            SaveMultiOutputConfig();
            AddPushWidget(newTarget->id);
        }

        nameInput_->clear();
        urlInput_->clear();
        keyInput_->clear();
    }

    void RemoveSelectedTarget()
    {
        auto item = outputsContainer_->currentItem();
        if (!item) {
            QMessageBox::information(this, "Multi-RTMP Pro", "Select a stream target from the list below first.");
            return;
        }
        auto id = item->data(Qt::UserRole).toString().toStdString();
        auto& global = GlobalMultiOutputConfig();
        MultiOutputConfig edited = global;
        edited.targets.remove_if([&](const OutputTargetConfigPtr& t) { return t->id == id; });
        ApplyEditedConfig(std::move(edited));
        nameInput_->clear();
        urlInput_->clear();
        keyInput_->clear();
    }

    std::list<PushWidget*> GetAllPushWidgets()
    {
        std::list<PushWidget*> result;
        std::unordered_set<PushWidget*> seen;
        for (int row = 0; row < outputsContainer_->count(); ++row) {
            auto item = outputsContainer_->item(row);
            if (!item) continue;
            auto itemContainer = dynamic_cast<PushWidgetItemContainer*>(outputsContainer_->itemWidget(item));
            auto pushWidget = itemContainer ? itemContainer->GetPushWidget() : nullptr;
            if (pushWidget && seen.insert(pushWidget).second) {
                result.push_back(pushWidget);
            }
        }
        for (auto pushWidget : stagedWidgets_) {
            if (pushWidget && seen.insert(pushWidget).second)
                result.push_back(pushWidget);
        }
        return result;
    }

    void SaveConfig()
    {
        SaveMultiOutputConfig();
    }

    void OnOutputMoved(const QModelIndex &parent, int start, int end, const QModelIndex &destination, int row)
    {
        if (parent != destination) return;
        const int count = outputsContainer_->count();
        if (count <= 0 || start < 0 || end < start || row < 0 || row > count) return;

        auto &targets = GlobalMultiOutputConfig().targets;
        std::unordered_map<std::string, OutputTargetConfigPtr> targetById;
        targetById.reserve(targets.size());
        for (auto &target : targets) {
            if (target) targetById.emplace(target->id, target);
        }

        std::remove_reference_t<decltype(targets)> reordered;
        for (int i = 0; i < count; ++i) {
            auto item = outputsContainer_->item(i);
            if (!item) continue;
            auto id = item->data(Qt::UserRole).toString().toStdString();
            auto it = targetById.find(id);
            if (it == targetById.end()) continue;
            reordered.emplace_back(it->second);
            targetById.erase(it);
        }

        if (!targetById.empty()) {
            for (auto &target : targets) {
                if (!target) continue;
                auto it = targetById.find(target->id);
                if (it == targetById.end()) continue;
                reordered.emplace_back(it->second);
                targetById.erase(it);
            }
        }

        targets.swap(reordered);
        SaveConfig();
        outputsContainer_->clearSelection();
    }

    void LoadConfig()
    {
        for (auto pushWidget : GetAllPushWidgets()) {
            pushWidget->setParent(nullptr);
            delete pushWidget;
        }
        stagedWidgets_.clear();
        outputsContainer_->clear();

        GlobalMultiOutputConfig() = {};
        if (!LoadMultiOutputConfig()) {
            return;
        }

        bool anySync = false;
        for (auto x : GlobalMultiOutputConfig().targets) {
            if (x->syncStart) anySync = true;
            AddPushWidget(x->id);
        }
        if (autoSyncCb_)
            autoSyncCb_->setChecked(anySync);
    }

    void ApplyEditedConfig(MultiOutputConfig edited)
    {
        auto& global = GlobalMultiOutputConfig();
        const MultiOutputConfig oldConfig = global;
        const auto oldWidgets = GetAllPushWidgets();
        GlobalConfigUpdateContext updateContext;

        DetachPushWidgets();
        for (auto pushWidget : oldWidgets)
            pushWidget->UpdateConfig(edited, updateContext);

        global = std::move(edited);

        std::unordered_map<std::string, PushWidget*> widgetsById;
        for (auto pushWidget : oldWidgets)
            widgetsById.emplace(pushWidget->GetTargetId(), pushWidget);

        for (const auto& target : global.targets) {
            auto existing = widgetsById.find(target->id);
            if (existing != widgetsById.end()) {
                AttachPushWidget(existing->second);
                widgetsById.erase(existing);
            } else {
                AddPushWidget(target->id);
            }
        }

        std::vector<std::string> failedDeletes;
        const auto remainingWidgets = stagedWidgets_;
        for (auto pushWidget : remainingWidgets) {
            if (!pushWidget->IsBusy()) {
                stagedWidgets_.remove(pushWidget);
                pushWidget->deleteLater();
                continue;
            }

            auto target = pushWidget->GetTargetConfig();
            if (target) {
                global.targets.push_back(target);
                if (target->videoConfig && !global.FindVideoConfig(*target->videoConfig)) {
                    auto videoConfig = oldConfig.FindVideoConfig(*target->videoConfig);
                    if (videoConfig)
                        global.videoConfig.push_back(videoConfig);
                }
                if (target->audioConfig && !global.FindAudioConfig(*target->audioConfig)) {
                    auto audioConfig = oldConfig.FindAudioConfig(*target->audioConfig);
                    if (audioConfig)
                        global.audioConfig.push_back(audioConfig);
                }
                failedDeletes.push_back(target->name);
            }
            AttachPushWidget(pushWidget);
        }

        SaveConfig();

        std::unordered_set<std::string> shownNotices;
        QStringList messages;
        for (const auto& notice : updateContext.notices) {
            if (shownNotices.insert(notice).second)
                messages.push_back(QString::fromUtf8(notice));
        }
        if (!failedDeletes.empty()) {
            messages.push_back(QString::fromUtf8(obs_module_text("Notice.DeleteFailed")));
            for (const auto& name : failedDeletes)
                messages.push_back(QString::fromUtf8(name));
        }
        if (!messages.empty()) {
            QMessageBox(
                QMessageBox::Icon::Information,
                obs_module_text("Notice.Title"),
                messages.join("\n"),
                QMessageBox::StandardButton::Ok,
                this
            ).exec();
        }
    }

private:
    QWidget* container_ = 0;
    QVBoxLayout* layout_ = 0;
    QScrollArea scroll_;
    QListWidget* outputsContainer_ = 0;
    QWidget* stagingContainer_ = nullptr;
    std::list<PushWidget*> stagedWidgets_;

    PushWidget* AddPushWidget(const std::string& targetId)
    {
        auto pushWidget = createPushWidget(targetId, stagingContainer_);
        AttachPushWidget(pushWidget);
        return pushWidget;
    }

    void DetachPushWidgets()
    {
        for (auto pushWidget : GetAllPushWidgets()) {
            if (pushWidget->parentWidget() == stagingContainer_)
                continue;
            pushWidget->setParent(stagingContainer_);
            stagedWidgets_.push_back(pushWidget);
        }
        outputsContainer_->clear();
    }

    void AttachPushWidget(PushWidget* pushWidget)
    {
        if (!pushWidget)
            return;

        stagedWidgets_.remove(pushWidget);
        auto shell = new PushWidgetItemContainer(outputsContainer_->viewport());
        shell->SetPushWidget(pushWidget);

        QListWidgetItem* listItem = new QListWidgetItem();
        listItem->setData(Qt::UserRole, QString::fromStdString(pushWidget->GetTargetId()));
        listItem->setSizeHint(shell->sizeHint());
        outputsContainer_->addItem(listItem);
        outputsContainer_->setItemWidget(listItem, shell);
        shell->installEventFilter(outputsContainer_);
        pushWidget->installEventFilter(outputsContainer_);
    }
};

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("obs-multi-rtmp", "en-US")
OBS_MODULE_AUTHOR("Shalu Mathew Abraham")

bool obs_module_load()
{
    auto mainwin = (QMainWindow*)obs_frontend_get_main_window();
    if (mainwin == nullptr)
        return false;
    QMetaObject::invokeMethod(mainwin, []() {
        s_service.uiThread_ = QThread::currentThread();
    });

    auto dock = new MultiOutputWidget();
    dock->setObjectName("obs-multi-rtmp-dock");
    if (!obs_frontend_add_dock_by_id("obs-multi-rtmp-dock", "Multi-RTMP Pro", dock))
    {
        delete dock;
        return false;
    }

    obs_hotkey_register_frontend(
        "obs-multi-rtmp.start_all",
        obs_module_text("Hotkey.StartAllTargets"),
        [](void* private_data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);
            if (!pressed || !dock)
                return;
            for (auto x : dock->GetAllPushWidgets())
                x->StartStreaming();
        },
        dock
    );
    obs_hotkey_register_frontend(
        "obs-multi-rtmp.stop_all",
        obs_module_text("Hotkey.StopAllTargets"),
        [](void* private_data, obs_hotkey_id, obs_hotkey_t*, bool pressed) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);
            if (!pressed || !dock)
                return;
            for (auto x : dock->GetAllPushWidgets())
                x->StopStreaming();
        },
        dock
    );

    blog(LOG_INFO, TAG "Multi-RTMP Pro version: %s by Shalu Mathew Abraham", PLUGIN_VERSION);

    obs_frontend_add_event_callback(
        [](enum obs_frontend_event event, void *private_data) {
            auto dock = static_cast<MultiOutputWidget*>(private_data);
            for (auto x : dock->GetAllPushWidgets())
                x->OnOBSEvent(event);

            if (event == obs_frontend_event::OBS_FRONTEND_EVENT_EXIT) {
                dock->SaveConfig();
            } else if (event == obs_frontend_event::OBS_FRONTEND_EVENT_PROFILE_CHANGED) {
                dock->LoadConfig();
            }
        }, dock
    );

    return true;
}

const char *obs_module_description(void)
{
    return "Multi-RTMP Pro - Multiple RTMP Output Plugin by Shalu Mathew Abraham";
}
