#include "window.h"

#include "deepseekclient.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QPushButton>
#include <QSaveFile>
#include <QScreen>
#include <QShortcut>
#include <QStandardPaths>
#include <QTextEdit>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>
#include <cmath>

namespace {
bool saveKey(const QString &path, const QString &key)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)
        || !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        return false;
    }
    const auto bytes = key.toUtf8();
    return file.write(bytes) == bytes.size() && file.commit();
}
}

Window::Window(DeepSeekClient &deepSeek, bool once, bool debug)
    : m_deepSeek(deepSeek),
      m_once(once),
      m_debug(debug),
      m_settings(QSettings::IniFormat, QSettings::UserScope,
                 QGuiApplication::desktopFileName(), QStringLiteral("settings")),
      m_text(new QTextEdit(this)),
      m_translation(new QTextEdit(this)),
      m_status(new QLabel(this)),
      m_target(new QComboBox(this)),
      m_translateButton(new QPushButton(tr("翻译"), this)),
      m_textRow(new QHBoxLayout)
{
    setWindowTitle(QGuiApplication::applicationDisplayName());
    setMinimumWidth(320);

    m_heightTimer.setSingleShot(true);
    m_heightTimer.setInterval(0);
    connect(&m_heightTimer, &QTimer::timeout, this, &Window::fitHeight);
    for (auto *editor : {m_text, m_translation}) {
        editor->setReadOnly(true);
        editor->setStyleSheet(QStringLiteral(
            "QTextEdit { font-family: monospace; font-size: 14px; "
            "background: palette(base); border: 1px solid palette(midlight); border-radius: 6px; }"));
        editor->document()->setDocumentMargin(12);
        connect(editor->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
                this, [this] { m_heightTimer.start(); });
    }
    m_text->setAccessibleName(tr("原文"));
    m_text->setPlainText(tr("按下 Alt+Shift+E 读取当前选区…"));
    m_translation->setAccessibleName(tr("DeepSeek 译文"));
    m_translation->hide();

    m_status->setStyleSheet(QStringLiteral("QLabel { color: palette(mid); font-size: 11px; }"));
    m_target->setAccessibleName(tr("翻译目标语言"));
    m_target->addItem(tr("简体中文"), QStringLiteral("Simplified Chinese"));
    m_target->addItem(tr("英语"), QStringLiteral("English"));
    const auto targetKey = QStringLiteral("translation/targetLanguage");
    const int savedTarget = m_target->findData(m_settings.value(targetKey));
    if (savedTarget >= 0)
        m_target->setCurrentIndex(savedTarget);
    connect(m_target, &QComboBox::currentIndexChanged, this, [this, targetKey] {
        m_settings.setValue(targetKey, m_target->currentData());
        m_settings.sync();
        clearTranslation();
    });
    auto *targetLabel = new QLabel(tr("目标语言："), this);
    targetLabel->setBuddy(m_target);
    m_translateButton->setEnabled(false);
    connect(m_translateButton, &QPushButton::clicked, this, &Window::translateSelection);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 14, 14, 10);
    m_textRow->addWidget(m_text, 1);
    m_textRow->addWidget(m_translation, 1);
    layout->addLayout(m_textRow, 1);
    layout->addWidget(m_status);
    auto *actions = new QHBoxLayout;
    actions->addWidget(targetLabel);
    actions->addWidget(m_target);
    actions->addWidget(m_translateButton);
    actions->addStretch();
    layout->addLayout(actions);

    m_focusTimer.setSingleShot(true);
    connect(&m_focusTimer, &QTimer::timeout, this, &Window::readWhenFocused);
    m_onceExitTimer.setSingleShot(true);
    connect(&m_onceExitTimer, &QTimer::timeout, qApp, &QCoreApplication::quit);
    new QShortcut(QKeySequence(Qt::Key_Escape), this, [this] { hide(); });
    new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this, &QCoreApplication::quit);

    const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    m_keyPath = QDir(config).filePath(QGuiApplication::desktopFileName()
                                     + QStringLiteral("/deepseek-api-key"));
    QFile keyFile(m_keyPath);
    if (keyFile.open(QIODevice::ReadOnly))
        m_apiKey = QString::fromUtf8(keyFile.readAll()).trimmed();
    connect(&m_deepSeek, &DeepSeekClient::finished, this, &Window::showTranslation);

    resize(560, sizeHint().height());
    if (m_once)
        m_onceExitTimer.start(6000);
}

void Window::trigger(bool autoTranslate, const QString &activationToken)
{
    m_status->clear();
    ++m_selectionRevision;
    m_selection.clear();
    m_autoTranslatePending = autoTranslate && !m_apiKey.isEmpty();
    clearTranslation();
    m_translateButton->setEnabled(false);
    if (isVisible() && !m_once) {
        hide();
        QTimer::singleShot(0, this, [this, revision = m_selectionRevision, activationToken] {
            if (revision == m_selectionRevision)
                showForSelection(activationToken);
        });
    } else {
        showForSelection(activationToken);
    }
}

void Window::showForSelection(const QString &activationToken)
{
    auto *targetScreen = QGuiApplication::screenAt(QCursor::pos());
    if (!targetScreen)
        targetScreen = QGuiApplication::primaryScreen();
    if (targetScreen) {
        const auto center = targetScreen->availableGeometry().center();
        move(center - QPoint(width() / 2, height() / 2));
    }
    m_awaitingFocus = true;
    m_focusTimer.start(1200);
    // Qt Wayland consumes the portal token when activating the window.
    if (!activationToken.isEmpty())
        qputenv("XDG_ACTIVATION_TOKEN", activationToken.toUtf8());
    show();
    raise();
    if (windowHandle())
        windowHandle()->requestActivate();
    if (!activationToken.isEmpty())
        qunsetenv("XDG_ACTIVATION_TOKEN");
    if (isActiveWindow())
        m_focusTimer.start(20);
}

void Window::readWhenFocused()
{
    if (!isActiveWindow()) {
        m_status->setText(tr("请点击窗口以读取选区。"));
        return;
    }

    m_awaitingFocus = false;
    m_selection = QGuiApplication::clipboard()->text(QClipboard::Selection);
    if (m_debug) {
        QTextStream(stderr) << "[slackjaw] 读到 " << m_selection.size() << " 个字符\n";
        if (m_once)
            QTextStream(stdout) << m_selection << Qt::endl;
    }

    m_translateButton->setEnabled(!m_selection.trimmed().isEmpty() && !m_translationRunning);
    if (m_selection.isEmpty()) {
        m_text->setPlainText(tr("（当前没有任何选中文本）"));
        m_status->clear();
    } else {
        m_text->setPlainText(m_selection);
        m_status->setText(tr("%1 个字符").arg(m_selection.size()));
    }
    translatePendingSelection();
}

void Window::clearTranslation()
{
    m_translationRevision.reset();
    m_translation->clear();
    m_heightTimer.start();
}

void Window::translatePendingSelection()
{
    if (m_autoTranslatePending && !m_translationRunning && !m_apiKey.isEmpty()
        && !m_selection.trimmed().isEmpty()) {
        translateSelection();
    }
}

void Window::translateSelection()
{
    if (m_translationRunning || m_selection.trimmed().isEmpty())
        return;

    const auto revision = m_selectionRevision;
    m_autoTranslatePending = false;
    m_onceExitTimer.stop();
    if (m_apiKey.isEmpty()) {
        bool accepted = false;
        const auto key = QInputDialog::getText(this, tr("DeepSeek API Key"),
            tr("输入你自己的 API Key。继续后将把当前选区发送给 DeepSeek。"),
            QLineEdit::Password, {}, &accepted).trimmed();
        if (!accepted || key.isEmpty())
            return;
        m_apiKey = key;
        if (!saveKey(m_keyPath, key))
            m_status->setText(tr("无法保存 API Key，本次运行仍可使用。"));
    }
    if (revision != m_selectionRevision)
        return;

    m_translationRevision = revision;
    m_translationRunning = true;
    m_translateButton->setEnabled(false);
    m_translation->setPlainText(tr("正在翻译…"));
    if (m_translation->isHidden()) {
        const int sourceWidth = m_text->width();
        const int expandedWidth = width() + m_textRow->spacing() + sourceWidth;
        m_text->setMinimumWidth(sourceWidth);
        m_translation->show();
        resize(std::min(expandedWidth, screen()->availableGeometry().width()), height());
    }
    m_heightTimer.start();
    const auto language = m_target->currentData().toString();
    if (m_debug)
        QTextStream(stderr) << "[slackjaw] 翻译目标：" << language << Qt::endl;
    m_deepSeek.translate(m_selection, language, m_apiKey);
}

void Window::showTranslation(const QString &translation, const QString &error, bool invalidKey)
{
    m_translationRunning = false;
    m_translateButton->setEnabled(!m_selection.trimmed().isEmpty());
    if (invalidKey)
        m_apiKey.clear();
    if (m_translationRevision == m_selectionRevision)
        m_translation->setPlainText(error.isEmpty() ? translation : error);
    translatePendingSelection();
}

void Window::fitHeight()
{
    const auto textHeight = [](const QTextEdit *editor) {
        return int(std::ceil(editor->document()->size().height())) + 2 * editor->frameWidth();
    };
    const int contentHeight = m_translation->isHidden()
        ? textHeight(m_text) : std::max(textHeight(m_text), textHeight(m_translation));
    const int minimum = layout()->minimumSize().height();
    const int controls = minimum - m_textRow->minimumSize().height();
    const int limit = screen()->availableGeometry().height() * 3 / 4;
    setFixedHeight(std::clamp(controls + contentHeight, minimum, std::max(minimum, limit)));
}

void Window::showPortalError(const QString &message)
{
    m_text->setPlainText(tr("全局快捷键注册失败\n\n%1").arg(message));
    show();
}

void Window::setShortcut(const QString &shortcut)
{
    m_status->setText(tr("快捷键：%1").arg(shortcut));
}

void Window::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    m_heightTimer.start();
}

void Window::hideEvent(QHideEvent *event)
{
    m_awaitingFocus = false;
    m_focusTimer.stop();
    QWidget::hideEvent(event);
    if (m_once)
        QCoreApplication::quit();
}

void Window::closeEvent(QCloseEvent *event)
{
    hide();
    event->ignore();
}

void Window::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && m_awaitingFocus && isActiveWindow())
        m_focusTimer.start(20);
}
