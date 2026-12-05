#include "AboutPage.h"
#include "app/version.h"
#include "services/UpdateManager.h"
#include "ui/models/UpdateStatusModel.h"
#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTextEdit>
#include <QVBoxLayout>

AboutPage::AboutPage(QWidget* parent)
    : QWidget(parent), m_status(std::make_unique<UpdateStatusModel>())
{
    setupUi();
}

AboutPage::~AboutPage() = default;

bool AboutPage::isUserDriven() const
{
    return m_status->isUserDriven();
}

QString AboutPage::loadChangelog() const
{
    QFile file(":/CHANGELOG.md");
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) return QString::fromUtf8(file.readAll());
    return tr("暂无更新说明。");
}

void AboutPage::setupUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(16);

    auto* header = new QHBoxLayout;
    header->setSpacing(20);
    m_iconLabel = new QLabel(this);
    const QPixmap icon(":/title_icon");
    if (!icon.isNull()) m_iconLabel->setPixmap(icon.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    m_iconLabel->setFixedSize(96, 96);
    header->addWidget(m_iconLabel, 0, Qt::AlignTop);

    auto* titleCol = new QVBoxLayout;
    titleCol->setSpacing(4);
    m_titleLabel = new QLabel(QApplication::applicationName().isEmpty() ? QStringLiteral("ImeAudio")
                                                                        : QApplication::applicationName(), this);
    m_titleLabel->setStyleSheet("font-size: 22pt; font-weight: bold;");   // 应用样式表会盖掉 setFont
    m_versionLabel = new QLabel(this);
    m_versionLabel->setStyleSheet("color: gray;");
    m_descriptionLabel = new QLabel(this);
    m_descriptionLabel->setWordWrap(true);
    titleCol->addWidget(m_titleLabel);
    titleCol->addWidget(m_versionLabel);
    titleCol->addSpacing(6);
    titleCol->addWidget(m_descriptionLabel);
    titleCol->addStretch();
    header->addLayout(titleCol, 1);
    layout->addLayout(header);

    auto* card = new QFrame(this);
    card->setObjectName("aboutCard");
    card->setStyleSheet("QFrame#aboutCard { background: palette(base); border: 1px solid palette(midlight); border-radius: 10px; }");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(10);
    m_statusLabel = new QLabel(card);
    m_statusLabel->setWordWrap(true);
    m_progress = new QProgressBar(card);
    m_progress->setRange(0, 100);
    m_progress->setTextVisible(true);
    m_checkBtn = new QPushButton(card);
    m_installBtn = new QPushButton(card);
    m_aboutQtBtn = new QPushButton(card);
    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    buttons->addWidget(m_checkBtn);
    buttons->addWidget(m_installBtn);
    buttons->addStretch();
    buttons->addWidget(m_aboutQtBtn);
    cardLayout->addWidget(m_statusLabel);
    cardLayout->addWidget(m_progress);
    cardLayout->addLayout(buttons);
    layout->addWidget(card);

    m_tabs = new QTabWidget(this);
    m_creditsText = new QTextBrowser(this);
    m_creditsText->setOpenExternalLinks(true);
    m_changelogText = new QTextEdit(this);
    m_changelogText->setReadOnly(true);
    m_changelogText->setMarkdown(loadChangelog());
    m_tabs->addTab(m_creditsText, QString());
    m_tabs->addTab(m_changelogText, QString());
    layout->addWidget(m_tabs, 1);

    connect(m_checkBtn, &QPushButton::clicked, this, [this]() {
        if (!m_updates) return;
        m_status->startCheck();
        refresh();
        m_updates->checkForUpdates();
    });
    connect(m_installBtn, &QPushButton::clicked, this, [this]() {
        if (!m_updates) return;
        m_status->startDownload();
        refresh();
        m_updates->downloadUpdate(UpdateManager::defaultDownloadPath());
    });
    connect(m_aboutQtBtn, &QPushButton::clicked, this, []() { QMessageBox::aboutQt(nullptr, "About Qt"); });

    retranslateUi();
}

void AboutPage::setUpdateManager(UpdateManager* updates)
{
    m_updates = updates;
    connect(updates, &UpdateManager::updateAvailable, this,
            [this](const QString& version, const QString&, const QString&) { m_status->available(version); refresh(); });
    connect(updates, &UpdateManager::upToDate, this, [this](const QString& v) { m_status->upToDate(v); refresh(); });
    connect(updates, &UpdateManager::updateError, this, [this](const QString& message) { m_status->failed(message); refresh(); });
    connect(updates, &UpdateManager::downloadProgress, this, [this](qint64 r, qint64 t) { m_status->progress(r, t); refresh(); });
    connect(updates, &UpdateManager::downloadFinished, this, [this]() { m_status->downloadFinished(); refresh(); });
}

void AboutPage::refresh()
{
    const UpdateStatusModel::View v = m_status->view();
    m_statusLabel->setText(v.text);
    m_statusLabel->setVisible(!v.text.isEmpty());
    m_checkBtn->setEnabled(v.checkEnabled);
    m_installBtn->setVisible(v.installVisible);
    m_progress->setVisible(v.progressVisible);
    if (v.progressVisible) {
        if (v.percent < 0) m_progress->setRange(0, 0);
        else { m_progress->setRange(0, 100); m_progress->setValue(v.percent); }
    }
}

void AboutPage::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange || event->type() == QEvent::ApplicationPaletteChange) retranslateUi();
    QWidget::changeEvent(event);
}

void AboutPage::retranslateUi()
{
    m_versionLabel->setText(tr("Version %1").arg(QString::fromLatin1(PROJECT_VERSION)));
    m_checkBtn->setText(tr("Check for Updates"));
    m_installBtn->setText(tr("Download and Install"));
    m_aboutQtBtn->setText(tr("About Qt"));
    // 模型里的文字在状态变化时才生成；换语言后重新取一遍
    refresh();

    m_descriptionLabel->setText(
        tr("ImeAudio 是一款专注于输入法语音辅助的桌面工具，"
           "支持音频采集、语音转换与快捷键控制，帮助你更高效地完成日常输入操作。"));

    // Kroko 社区模型为 CC-BY-SA 许可，要求注明来源
    const QStringList credits = {
        tr("语音识别基于 sherpa-onnx（k2-fsa，Apache-2.0）。"
           "英、法、德、西语实时字幕使用 Kroko ASR 社区模型（Banafo，https://kroko.ai，CC-BY-SA 许可）。"),
        tr("本地离线翻译使用 Firefox Translations 的 Bergamot 模型（Mozilla，MPL-2.0，https://github.com/mozilla/firefox-translations-models）。"),
        tr("尼泊尔语识别使用 Indic-Transcribe 模型（Indic Open Model License）。"
           "Built with Indic-Transcribe from Bodhan AI / AI4Bharat。"),
    };
    static const QRegularExpression url(QStringLiteral("(https?://[A-Za-z0-9./_-]+)"));
    QString html;
    for (const QString& c : credits) {
        QString p = c.toHtmlEscaped();
        p.replace(url, QStringLiteral("<a href=\"\\1\">\\1</a>"));
        html += QStringLiteral("<p>") + p + QStringLiteral("</p>");
    }
    m_creditsText->document()->setDefaultStyleSheet(QStringLiteral("a { color: %1; }").arg(palette().color(QPalette::Link).name()));
    m_creditsText->setHtml(html);
    m_tabs->setTabText(0, tr("开源组件与许可"));
    m_tabs->setTabText(1, tr("更新说明"));
}
