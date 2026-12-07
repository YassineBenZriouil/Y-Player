#pragma once

#include <QStringList>
#include <QWidget>

class QKeySequence;
class QVBoxLayout;
class QVariantAnimation;
class QTimer;

namespace yp::ui {

class WelcomeDropZone;
class WelcomeHero;

// What the video area shows while nothing is loaded: the Y-Player mark and wordmark, a drop zone
// with the Open button, and the five most recent files. Drawn from the YBZ tokens of the current
// theme (ui/Theme.h currentPalette(); the system palette under Windows high contrast), re-read on
// every palette or style change. The mark's light moves every few seconds unless reducedMotion().
class WelcomeView : public QWidget {
    Q_OBJECT
public:
    explicit WelcomeView(QWidget* parent = nullptr);

    // Newest first, as RecentFiles::items() gives them; the first five are listed.
    void setRecentFiles(const QStringList& paths);

    // The shortcut named in the drop zone ("or press ⌘O"); pass the File > Open action's shortcut.
    void setOpenShortcut(const QKeySequence& shortcut);

Q_SIGNALS:
    void openRequested();
    void recentFileRequested(const QString& path);
    void filesDropped(const QStringList& paths);

protected:
    void paintEvent(QPaintEvent* event) override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    void rebuildRecent();
    void fitToHeight();
    void updateMotion();
    void stepLight();

    WelcomeHero* hero_ = nullptr;
    WelcomeDropZone* zone_ = nullptr;
    QWidget* recentBox_ = nullptr;
    QVBoxLayout* recentLayout_ = nullptr;
    QStringList recent_;
    QList<QWidget*> rows_;
    QTimer* idle_ = nullptr;
    QVariantAnimation* fade_ = nullptr;
    int lightStep_ = 0;
};

}  // namespace yp::ui
