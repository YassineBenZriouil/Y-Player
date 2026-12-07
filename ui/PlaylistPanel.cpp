#include "ui/PlaylistPanel.h"

#include "ui/Icons.h"
#include "ui/PlaylistModel.h"
#include "ui/Theme.h"
#include "ui/YbzTokens.h"

#include <QAction>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace yp::ui {
namespace {

QColor ink(std::uint32_t value) {
    return QColor::fromRgb(value);
}

constexpr int kRowHeight = ybz::size::controlSm;  // 32 px rows: dense, still an easy target
constexpr int kMarkerIcon = ybz::size::iconSm;     // playing-row marker

// Row painter: a leading column with the 1-based number (ghost grey, tabular figures) or, on the
// playing entry, the play mark in the active ink; then the file name. Hover = state-hover,
// selection = state-active, the playing entry is semibold text-primary. Under Windows high
// contrast the standard delegate paints in system colours.
class PlaylistDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        if (nativeContrastActive()) return QStyledItemDelegate::sizeHint(option, index);
        return {option.rect.width(), kRowHeight};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        if (nativeContrastActive()) {
            QStyledItemDelegate::paint(painter, option, index);
            return;
        }
        const ybz::Palette& t = currentPalette();
        const bool selected = (option.state & QStyle::State_Selected) != 0;
        const bool hovered = (option.state & QStyle::State_MouseOver) != 0;
        const bool current = index.data(PlaylistModel::CurrentRole).toBool();
        const QRectF row = QRectF(option.rect).adjusted(0, 1, 0, -1);

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        if (selected || hovered) {
            QPainterPath fill;
            fill.addRoundedRect(row, ybz::radius::chip, ybz::radius::chip);
            painter->fillPath(fill, ink(selected ? t.active : t.hover));
        }

        // Leading column, wide enough for the largest row number.
        QFont numberFont = option.font;
        numberFont.setPixelSize(ybz::type::caption);
        const QFontMetrics numberMetrics(numberFont);
        const int rows = index.model()->rowCount();
        const int digits = std::max(2, static_cast<int>(QString::number(rows).size()));
        const int lead = numberMetrics.horizontalAdvance(QString(digits, QLatin1Char('0'))) + ybz::space::s3 * 2;
        const QRect leadRect(option.rect.x(), option.rect.y(), lead, option.rect.height());
        if (current) {
            const QRect mark(leadRect.right() - ybz::space::s2 - kMarkerIcon + 1,
                             leadRect.center().y() - kMarkerIcon / 2 + 1, kMarkerIcon, kMarkerIcon);
            glyphIcon(Glyph::Play, GlyphTone::Active).paint(painter, mark);
        } else {
            painter->setFont(numberFont);
            painter->setPen(ink(selected ? t.text4 : t.text5));
            painter->drawText(leadRect.adjusted(0, 0, -ybz::space::s2, 0), Qt::AlignRight | Qt::AlignVCenter,
                              QString::number(index.row() + 1));
        }

        QFont nameFont = option.font;
        if (current) nameFont.setWeight(QFont::DemiBold);
        painter->setFont(nameFont);
        painter->setPen(ink(current || selected ? t.text1 : t.text2));
        const QRect nameRect = option.rect.adjusted(lead + ybz::space::s2, 0, -ybz::space::s2, 0);
        const QString name = QFontMetrics(nameFont).elidedText(index.data(Qt::DisplayRole).toString(),
                                                               Qt::ElideMiddle, nameRect.width());
        painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter, name);
        painter->restore();
    }
};

// List view with the YBZ empty state: a title and one line of help, left-aligned at the top.
class PlaylistView final : public QListView {
public:
    using QListView::QListView;

    void setEmptyText(const QString& title, const QString& help) {
        emptyTitle_ = title;
        emptyHelp_ = help;
    }

protected:
    void paintEvent(QPaintEvent* event) override {
        QListView::paintEvent(event);
        if (model() == nullptr || model()->rowCount() > 0 || nativeContrastActive()) return;
        const ybz::Palette& t = currentPalette();
        QPainter p(viewport());
        const QRect area = viewport()->rect().adjusted(ybz::space::s3, ybz::space::s3, -ybz::space::s3, 0);
        QFont titleFont = font();
        titleFont.setWeight(QFont::DemiBold);
        p.setFont(titleFont);
        p.setPen(ink(t.text1));
        const int titleHeight = QFontMetrics(titleFont).height();
        p.drawText(QRect(area.x(), area.y(), area.width(), titleHeight), Qt::AlignLeft | Qt::AlignVCenter, emptyTitle_);
        p.setFont(font());
        p.setPen(ink(t.text4));
        p.drawText(QRect(area.x(), area.y() + titleHeight + ybz::space::s1, area.width(), area.height()),
                   Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, emptyHelp_);
    }

private:
    QString emptyTitle_;
    QString emptyHelp_;
};

QToolButton* iconButton(QWidget* parent, Glyph glyph, const QString& text, int iconSize) {
    auto* button = new QToolButton(parent);
    button->setIcon(glyphIcon(glyph));
    button->setIconSize(QSize(iconSize, iconSize));
    button->setToolTip(text);
    button->setAccessibleName(text);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

}  // namespace

PlaylistPanel::PlaylistPanel(PlaylistModel& model, QWidget* parent) : QDockWidget(tr("Playlist"), parent) {
    setObjectName(QStringLiteral("playlistDock"));
    setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);

    // Header: "PLAYLIST" micro-label, the entry count, a close button.
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("ybzPanelHeader"));
    auto* headerRow = new QHBoxLayout(header);
    headerRow->setContentsMargins(ybz::space::s4, ybz::space::s2, ybz::space::s2, ybz::space::s2);
    headerRow->setSpacing(ybz::space::s2);
    auto* title = new QLabel(tr("Playlist"), header);
    title->setProperty("ybzRole", QStringLiteral("label"));
    count_ = new QLabel(header);
    count_->setProperty("ybzRole", QStringLiteral("count"));
    count_->setAccessibleName(tr("Number of files"));
    auto* close = iconButton(header, Glyph::Close, tr("Close"), ybz::size::iconSm);
    connect(close, &QToolButton::clicked, this, &QDockWidget::close);
    headerRow->addWidget(title);
    headerRow->addStretch(1);
    headerRow->addWidget(count_);
    headerRow->addWidget(close);
    setTitleBarWidget(header);

    auto* body = new QWidget(this);
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* view = new PlaylistView(body);
    view->setEmptyText(tr("No files yet"), tr("Drop files here, or click + below."));
    view_ = view;
    view_->setObjectName(QStringLiteral("ybzPlaylist"));
    view_->setModel(&model);
    view_->setItemDelegate(new PlaylistDelegate(view_));
    view_->setUniformItemSizes(true);  // O(1) layout for very large playlists
    view_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view_->setDragDropMode(QAbstractItemView::DragDrop);
    view_->setDefaultDropAction(Qt::MoveAction);
    view_->setDropIndicatorShown(true);
    view_->setFrameShape(QFrame::NoFrame);
    view_->setMouseTracking(true);
    view_->viewport()->setAttribute(Qt::WA_Hover);
    view_->setAccessibleName(tr("Playlist"));
    view_->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(view_, 1);

    connect(view_, &QListView::activated, this, [this](const QModelIndex& i) { Q_EMIT playRequested(i.row()); });

    auto* remove = new QAction(tr("Remove"), view_);
    remove->setShortcut(QKeySequence::Delete);
    remove->setShortcutContext(Qt::WidgetShortcut);
    connect(remove, &QAction::triggered, this, [this] {
        if (const QList<int> rows = selectedRows(); !rows.isEmpty()) Q_EMIT removeRequested(rows);
    });
    view_->addAction(remove);

    connect(view_, &QListView::customContextMenuRequested, this, [this, remove](const QPoint& pos) {
        QMenu menu(this);
        const QModelIndex at = view_->indexAt(pos);
        if (at.isValid()) {
            menu.addAction(glyphIcon(Glyph::Play, GlyphTone::Label), tr("Play"), this,
                           [this, at] { Q_EMIT playRequested(at.row()); });
        }
        menu.addAction(remove);
        menu.addSeparator();
        menu.addAction(glyphIcon(Glyph::Add, GlyphTone::Label), tr("Add Files..."), this, &PlaylistPanel::addRequested);
        menu.addAction(glyphIcon(Glyph::Trash, GlyphTone::Label), tr("Clear Playlist"), this,
                       &PlaylistPanel::clearRequested);
        menu.exec(view_->viewport()->mapToGlobal(pos));
    });
    remove->setIcon(glyphIcon(Glyph::Remove, GlyphTone::Label));

    // Footer: icon actions on the chrome surface.
    auto* footer = new QWidget(body);
    footer->setObjectName(QStringLiteral("ybzPanelFooter"));
    auto* buttons = new QHBoxLayout(footer);
    buttons->setContentsMargins(ybz::space::s2, ybz::space::s1, ybz::space::s2, ybz::space::s1);
    buttons->setSpacing(ybz::space::s1);
    auto* add = iconButton(footer, Glyph::Add, tr("Add..."), ybz::size::iconButton);
    removeButton_ = iconButton(footer, Glyph::Remove, tr("Remove"), ybz::size::iconButton);
    clearButton_ = iconButton(footer, Glyph::Trash, tr("Clear"), ybz::size::iconButton);
    connect(add, &QToolButton::clicked, this, &PlaylistPanel::addRequested);
    connect(removeButton_, &QToolButton::clicked, remove, &QAction::trigger);
    connect(clearButton_, &QToolButton::clicked, this, &PlaylistPanel::clearRequested);
    buttons->addWidget(add);
    buttons->addWidget(removeButton_);
    buttons->addStretch(1);
    buttons->addWidget(clearButton_);
    layout->addWidget(footer);
    setWidget(body);

    connect(&model, &QAbstractItemModel::rowsInserted, this, &PlaylistPanel::updateCounts);
    connect(&model, &QAbstractItemModel::rowsRemoved, this, &PlaylistPanel::updateCounts);
    connect(&model, &QAbstractItemModel::modelReset, this, &PlaylistPanel::updateCounts);
    connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &PlaylistPanel::updateCounts);
    updateCounts();
}

void PlaylistPanel::updateCounts() {
    const int rows = view_->model()->rowCount();
    count_->setText(rows > 0 ? QString::number(rows) : QString());
    removeButton_->setEnabled(view_->selectionModel()->hasSelection());
    clearButton_->setEnabled(rows > 0);
}

QList<int> PlaylistPanel::selectedRows() const {
    QList<int> rows;
    for (const QModelIndex& i : view_->selectionModel()->selectedIndexes()) rows << i.row();
    return rows;
}

void PlaylistPanel::scrollToRow(int row) {
    if (row >= 0) view_->scrollTo(view_->model()->index(row, 0));
}

}  // namespace yp::ui
