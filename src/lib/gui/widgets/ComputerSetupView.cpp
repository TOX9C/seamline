/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerSetupView.h"

#include "ComputerSetupModel.h"
#include "Symbols.h"
#include "dialogs/ComputerSettingsDialog.h"
#include "gui/Theme.h"

#include <QDrag>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QHeaderView>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QStyledItemDelegate>

using namespace deskflow::gui;

namespace {

void paintScreen(QPainter &painter, const QRectF &cell, const Computer &computer, bool selected)
{
  constexpr qreal kGap = 4;
  constexpr qreal kRadius = 9;
  constexpr qreal kIcon = 22;
  constexpr qreal kLine = 18;
  const auto tile = cell.adjusted(kGap, kGap, -kGap, -kGap);
  painter.save();
  painter.setRenderHint(QPainter::Antialiasing);
  if (computer.isNull()) {
    painter.setPen(QPen(theme::color("@line"), 1, Qt::DashLine));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(tile, kRadius, kRadius);
    painter.restore();
    return;
  }

  const bool here = computer.isServer();
  painter.setPen(QPen(theme::color(selected ? "@accent" : here ? "@primary" : "@control"), selected ? 2 : 1));
  painter.setBrush(theme::color(here ? "@primary" : "@hover"));
  painter.drawRoundedRect(tile, kRadius, kRadius);

  const auto ink = here ? QColor(Qt::white) : theme::color("@ink");
  const auto lines = computer.label().split(QLatin1Char('\n'));
  auto top = tile.center().y() - (kIcon + 4 + kLine * lines.size()) / 2;
  paintSymbol(painter, Symbol::Display, QRectF(tile.center().x() - kIcon / 2, top, kIcon, kIcon), ink);
  top += kIcon + 4;
  painter.setPen(ink);
  const auto width = tile.width() - 12;
  for (const auto &line : lines) {
    painter.drawText(
        QRectF(tile.left() + 6, top, width, kLine), Qt::AlignCenter,
        painter.fontMetrics().elidedText(line, Qt::ElideMiddle, static_cast<int>(width))
    );
    top += kLine;
  }
  painter.restore();
}

class ScreenDelegate final : public QStyledItemDelegate
{
public:
  using QStyledItemDelegate::QStyledItemDelegate;

  void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override
  {
    const auto *model = qobject_cast<const ComputerSetupModel *>(index.model());
    painter->setFont(option.font);
    paintScreen(*painter, option.rect, model->computer(index), option.state.testFlag(QStyle::State_Selected));
  }
};

} // namespace

ComputerSetupView::ComputerSetupView(QWidget *parent) : QTableView(parent)
{
  setItemDelegate(new ScreenDelegate(this));
  setShowGrid(false);
  setDropIndicatorShown(true);
  setDragDropMode(DragDrop);
  setSelectionMode(SingleSelection);

  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

  horizontalHeader()->hide();
  verticalHeader()->hide();
}

void ComputerSetupView::setModel(QAbstractItemModel *model)
{
  QTableView::setModel(model);
  setTableSize();
}

ComputerSetupModel *ComputerSetupView::model() const
{
  return qobject_cast<ComputerSetupModel *>(QTableView::model());
}

void ComputerSetupView::showComputerConfig(int col, int row)
{
  ComputerSettingsDialog dlg(this, &model()->computer(col, row), &model()->m_computers);
  dlg.exec();
  Q_EMIT model()->computersChanged();
}

void ComputerSetupView::setTableSize()
{
  for (int i = 0; i < model()->columnCount(); i++)
    setColumnWidth(i, viewport()->width() / model()->columnCount());

  for (int i = 0; i < model()->rowCount(); i++)
    setRowHeight(i, viewport()->height() / model()->rowCount());
}

void ComputerSetupView::resizeEvent(QResizeEvent *event)
{
  setTableSize();
  QTableView::resizeEvent(event);
}

void ComputerSetupView::mouseDoubleClickEvent(QMouseEvent *event)
{
  if (event->buttons() & Qt::LeftButton) {
    int col = columnAt(event->pos().x());
    int row = rowAt(event->pos().y());

    if (!model()->computer(col, row).isNull()) {
      showComputerConfig(col, row);
    }
  } else
    event->ignore();
}

void ComputerSetupView::dragEnterEvent(QDragEnterEvent *event)
{
  // we accept anything that enters us by a drag as long as the
  // mime type is okay. anything else is dealt with in dragMoveEvent()
  if (event->mimeData()->hasFormat(ComputerSetupModel::mimeType()))
    event->accept();
  else
    event->ignore();
}

void ComputerSetupView::dragMoveEvent(QDragMoveEvent *event)
{
  if (event->mimeData()->hasFormat(ComputerSetupModel::mimeType())) {
    // where does the event come from? myself or someone else?
    if (event->source() == this) {
      // myself is ok, but then it must be a move action, never a copy
      event->setDropAction(Qt::MoveAction);
      event->accept();
    } else {
      const auto &point = event->position().toPoint();
      int col = columnAt(point.x());
      int row = rowAt(point.y());

      // a drop from outside is not allowed if there's a computer already there.
      if (!model()->computer(col, row).isNull())
        event->ignore();
      else {
        event->acceptProposedAction();
      }
    }
  } else
    event->ignore();
}

// this is reimplemented from QAbstractItemView::startDrag()
void ComputerSetupView::startDrag(Qt::DropActions)
{
  QModelIndexList indexes = selectedIndexes();

  if (indexes.count() != 1)
    return;

  QMimeData *pData = model()->mimeData(indexes);
  if (pData == nullptr)
    return;

  const auto size = visualRect(indexes[0]).size();
  QPixmap pixmap(size * devicePixelRatioF());
  pixmap.setDevicePixelRatio(devicePixelRatioF());
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  painter.setFont(font());
  paintScreen(painter, QRectF(QPointF(), size), model()->computer(indexes[0]), false);
  painter.end();
  auto *pDrag = new QDrag(this);
  pDrag->setPixmap(pixmap);
  pDrag->setMimeData(pData);
  pDrag->setHotSpot(QPoint(size.width() / 2, size.height() / 2));

  if (pDrag->exec(Qt::MoveAction, Qt::MoveAction) == Qt::MoveAction) {
    selectionModel()->clear();

    // make sure to only delete the drag source if computerss weren't swapped
    // see ComputerSetupModel::dropMimeData
    if (!model()->computer(indexes[0]).swapped())
      model()->computer(indexes[0]) = Computer();
    else
      model()->computer(indexes[0]).setSwapped(false);

    Q_EMIT model()->computersChanged();
  }
}
