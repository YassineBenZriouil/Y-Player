#pragma once

#include <QDockWidget>

class QLabel;
class QListView;
class QToolButton;

namespace yp::ui {

class PlaylistModel;

// Dockable playlist: double-click/Enter plays, Delete removes, drag to reorder, drop files to add.
// YBZ layout (ADR-024): a micro-label header with the entry count and a close button, numbered
// rows with the playing entry marked, an empty state, and icon actions in a footer.
class PlaylistPanel : public QDockWidget {
    Q_OBJECT
public:
    PlaylistPanel(PlaylistModel& model, QWidget* parent = nullptr);

    [[nodiscard]] QList<int> selectedRows() const;
    void scrollToRow(int row);

Q_SIGNALS:
    void playRequested(int row);
    void removeRequested(const QList<int>& rows);
    void addRequested();
    void clearRequested();

private:
    void updateCounts();

    QListView* view_ = nullptr;
    QLabel* count_ = nullptr;
    QToolButton* removeButton_ = nullptr;
    QToolButton* clearButton_ = nullptr;
};

}  // namespace yp::ui
