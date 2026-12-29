// SPDX-License-Identifier: GPL-3.0-or-later
// Patti'studio: choose trims without importing their source files again.
#pragma once

#include <algorithm>
#include <QBoxLayout>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QShortcut>
#include <QTreeWidget>

class SavedCutPicker final : public QDialog
{
public:
    explicit SavedCutPicker(bool race, QWidget *parent = nullptr)
        : QDialog(parent)
        , m_race(race)
    {
        setWindowTitle(tr("Saved Cuts"));
        resize(race ? 700 : 940, 480);
        auto layout = new QVBoxLayout(this);
        auto search = new QLineEdit;
        search->setPlaceholderText(tr("Search by name, source file or start time"));
        search->setClearButtonEnabled(true);
        layout->addWidget(search);
        auto panes = new QHBoxLayout;
        layout->addLayout(panes, 1);
        m_tree = new QTreeWidget;
        m_tree->setRootIsDecorated(false);
        m_tree->setIconSize(QSize(96, 54));
        m_tree->setUniformRowHeights(true);
        m_tree->setHeaderLabels({tr("Cut"), tr("Start"), tr("Duration"), tr("Type")});
        m_tree->header()->setStretchLastSection(false);
        m_tree->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_tree->setSelectionMode(race ? QAbstractItemView::SingleSelection : QAbstractItemView::ExtendedSelection);
        panes->addWidget(m_tree, 3);
        if (!race) {
            auto sequence = new QVBoxLayout;
            panes->addLayout(sequence, 1);
            sequence->addWidget(new QLabel(tr("Edit order")));
            m_queue = new QListWidget;
            m_queue->setIconSize(QSize(64, 36));
            m_queue->setDragDropMode(QAbstractItemView::InternalMove);
            m_queue->setDefaultDropAction(Qt::MoveAction);
            m_queue->setToolTip(tr("Drag to reorder. Delete removes only this occurrence."));
            sequence->addWidget(m_queue, 1);
            auto tools = new QHBoxLayout;
            m_add = new QPushButton(tr("Add selected"));
            m_remove = new QPushButton(tr("Remove"));
            tools->addWidget(m_add);
            tools->addWidget(m_remove);
            sequence->addLayout(tools);
            auto del = new QShortcut(QKeySequence::Delete, m_queue);
            del->setContext(Qt::WidgetShortcut);
            connect(del, &QShortcut::activated, m_remove, &QPushButton::click);
            connect(m_add, &QPushButton::clicked, this, [this] {
                const auto rows = selection();
                for (int i : rows)
                    enqueue(i);
                m_tree->clearSelection();
            });
            connect(m_remove, &QPushButton::clicked, this, [this] {
                delete m_queue->takeItem(m_queue->currentRow());
                updateState();
            });
            connect(m_queue, &QListWidget::currentRowChanged, this, [this] { updateState(); });
        }
        m_hint = new QLabel;
        m_hint->setWordWrap(true);
        layout->addWidget(m_hint);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        m_ok = buttons->button(QDialogButtonBox::Ok);
        m_ok->setText(race ? tr("Use Cut") : tr("Add at Playhead"));
        layout->addWidget(buttons);
        connect(m_tree, &QTreeWidget::itemSelectionChanged, this, [this] { updateState(); });
        connect(search, &QLineEdit::textChanged, this, [this](const QString &query) {
            m_tree->clearSelection();
            const auto term = query.trimmed();
            for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
                auto item = m_tree->topLevelItem(i);
                item->setHidden(!item->data(0, Qt::UserRole).toString().contains(term, Qt::CaseInsensitive));
            }
        });
        connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem *item) {
            if (m_race)
                accept();
            else {
                enqueue(m_tree->indexOfTopLevelItem(item));
                m_tree->clearSelection();
            }
        });
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        updateState();
    }

    void addCut(const QString &title, const QString &path, const QString &start,
                const QString &duration, const QString &type, const QImage &thumb)
    {
        auto item = new QTreeWidgetItem(m_tree, {title, start, duration, type});
        item->setData(0, Qt::UserRole, title + ' ' + path + ' ' + start);
        item->setToolTip(0, path);
        item->setSizeHint(0, QSize(120, 60));
        if (!thumb.isNull())
            item->setIcon(0, QIcon(QPixmap::fromImage(thumb)));
        if (m_tree->topLevelItemCount() == 1)
            updateState();
    }

    QList<int> chosen() const
    {
        if (!m_queue || !m_queue->count())
            return selection();
        QList<int> result;
        for (int i = 0; i < m_queue->count(); ++i)
            result << m_queue->item(i)->data(Qt::UserRole).toInt();
        return result;
    }

private:
    QList<int> selection() const
    {
        QList<int> rows;
        for (auto item : m_tree->selectedItems())
            if (!item->isHidden())
                rows << m_tree->indexOfTopLevelItem(item);
        std::sort(rows.begin(), rows.end());
        return rows;
    }

    void enqueue(int row)
    {
        auto source = m_tree->topLevelItem(row);
        if (!source)
            return;
        auto item = new QListWidgetItem(source->icon(0), source->text(0) + '\n' + source->text(1), m_queue);
        item->setData(Qt::UserRole, row);
        item->setToolTip(source->toolTip(0));
        m_queue->setCurrentItem(item);
        updateState();
    }

    void updateState()
    {
        const auto selected = m_tree->selectedItems().size();
        const int queued = m_queue ? m_queue->count() : 0;
        if (m_queue) {
            m_add->setEnabled(selected > 0);
            m_remove->setEnabled(m_queue->currentRow() >= 0);
        }
        m_ok->setEnabled(queued > 0 || selected > 0);
        if (!m_tree->topLevelItemCount())
            m_hint->setText(m_race ? tr("Save video cuts from files using Timeline > Selection > Saved Cuts.")
                                   : tr("Right-click timeline clips and choose Saved Cuts to store them here."));
        else if (m_race)
            m_hint->setText(tr("Use the original video and its trim points without timeline effects."));
        else if (queued)
            m_hint->setText(tr("Only the %1 cuts in Edit order will be added. Drag to reorder or double-click another cut to include it.").arg(queued));
        else
            m_hint->setText(tr("Select cuts with Ctrl or Shift to add them on new tracks in list order. Double-click to build your own order."));
    }

    bool m_race;
    QTreeWidget *m_tree;
    QListWidget *m_queue{nullptr};
    QLabel *m_hint;
    QPushButton *m_add{nullptr};
    QPushButton *m_remove{nullptr};
    QPushButton *m_ok;
};
