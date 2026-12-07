#pragma once

#include <QSettings>
#include <QTimer>
#include <QWidget>

#include <optional>

class DeepSeekClient;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QTextEdit;

class Window final : public QWidget
{
public:
    Window(DeepSeekClient &deepSeek, bool once, bool debug);
    void trigger(bool autoTranslate = false, const QString &activationToken = {});
    void showPortalError(const QString &message);
    void setShortcut(const QString &shortcut);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void showForSelection(const QString &activationToken);
    void readWhenFocused();
    void clearTranslation();
    void translateSelection();
    void translatePendingSelection();
    void showTranslation(const QString &translation, const QString &error, bool invalidKey);
    void fitHeight();

    DeepSeekClient &m_deepSeek;
    const bool m_once;
    const bool m_debug;
    QSettings m_settings;
    QTextEdit *m_text;
    QTextEdit *m_translation;
    QLabel *m_status;
    QComboBox *m_target;
    QPushButton *m_translateButton;
    QHBoxLayout *m_textRow;
    QTimer m_heightTimer;
    QTimer m_focusTimer;
    QTimer m_onceExitTimer;
    QString m_keyPath;
    QString m_apiKey;
    QString m_selection;
    quint64 m_selectionRevision = 0;
    std::optional<quint64> m_translationRevision;
    bool m_awaitingFocus = false;
    bool m_translationRunning = false;
    bool m_autoTranslatePending = false;
};
