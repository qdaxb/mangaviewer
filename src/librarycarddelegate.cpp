#include "librarycarddelegate.h"
#include "librarytheme.h"

#include <QPainter>
#include <QPainterPath>
#include <QApplication>
#include <QFontMetrics>

LibraryCardDelegate::LibraryCardDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QSize LibraryCardDelegate::sizeHint(const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    Q_UNUSED(option);
    const int kind = index.data(KindRole).toInt();
    if (kind == 2)
        return QSize(option.rect.width() > 0 ? option.rect.width() : 400,
                     LibraryTheme::chapterRowH());
    if (kind == 1)
        return QSize(LibraryTheme::cardW(), LibraryTheme::recentH());
    return QSize(LibraryTheme::cardW(), LibraryTheme::cardH());
}

void LibraryCardDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::TextAntialiasing, true);

    const int kind = index.data(KindRole).toInt();
    if (kind == 2)
        paintChapterRow(painter, option, index);
    else
        paintSeriesCard(painter, option, index, kind == 1);

    painter->restore();
}

void LibraryCardDelegate::paintSeriesCard(QPainter *painter,
                                          const QStyleOptionViewItem &option,
                                          const QModelIndex &index,
                                          bool compact) const
{
    const QRect rect = option.rect;
    const bool hover = option.state & QStyle::State_MouseOver;
    const bool selected = option.state & QStyle::State_Selected;

    QColor fill(LibraryTheme::card());
    if (hover || selected)
        fill = QColor(LibraryTheme::cardHover());

    QPainterPath cardPath;
    cardPath.addRoundedRect(rect, 12, 12);
    painter->fillPath(cardPath, fill);

    if (hover || selected) {
        QPen pen(QColor(LibraryTheme::accent()), 1);
        painter->setPen(pen);
        painter->drawPath(cardPath);
    } else {
        QPen pen(QColor(LibraryTheme::border()), 1);
        painter->setPen(pen);
        painter->drawPath(cardPath);
    }

    const int pad = 8;
    QRect content = rect.adjusted(pad, pad, -pad, -pad);
    const QString title = index.data(TitleRole).toString();

    const int badgeH = compact ? 0 : 18;
    const int subH = compact ? 0 : 16;
    const int metaBlock = compact ? 0 : (subH + 2 + badgeH);
    const int titleRoom = compact ? 18 : 34;
    const int coverW = qMin(compact ? 96 : LibraryTheme::coverW(), content.width());
    const int coverHWanted = compact ? 110 : LibraryTheme::coverH();
    const int coverH = qMin(coverHWanted,
                            qMax(120, content.height() - titleRoom - metaBlock - 8));
    QRect coverRect(content.left() + (content.width() - coverW) / 2, content.top(), coverW, coverH);

    QPixmap cover = qvariant_cast<QPixmap>(index.data(CoverRole));
    QPainterPath coverPath;
    coverPath.addRoundedRect(coverRect, 12, 12);
    painter->setClipPath(coverPath);
    painter->fillRect(coverRect, QColor(LibraryTheme::border()));
    QString initial = title.isEmpty() ? QStringLiteral("?") : title.left(1).toUpper();
    QFont initialFont = option.font;
    initialFont.setPixelSize(compact ? 28 : 42);
    initialFont.setBold(true);
    painter->setFont(initialFont);
    painter->setPen(QColor(LibraryTheme::muted()));
    painter->drawText(coverRect, Qt::AlignCenter, initial);
    if (!cover.isNull()) {
        QPixmap scaled = cover.scaled(coverRect.size(), Qt::KeepAspectRatioByExpanding,
                                      Qt::SmoothTransformation);
        const int xOff = (scaled.width() - coverRect.width()) / 2;
        const int yOff = (scaled.height() - coverRect.height()) / 2;
        painter->drawPixmap(coverRect, scaled, QRect(xOff, yOff, coverRect.width(), coverRect.height()));
    }
    painter->setClipping(false);

    // Reserve bottom strip for subtitle + badge; keep cover + title above.
    const int titleBottomLimit = rect.bottom() - pad - metaBlock - 2;

    QFont titleFont = option.font;
    titleFont.setPixelSize(compact ? 13 : 16);
    titleFont.setBold(true);
    QFontMetrics titleFm(titleFont);
    int y = coverRect.bottom() + 4;
    const int titleMaxH = compact
            ? titleFm.height()
            : qBound(titleFm.height(), titleBottomLimit - y, titleFm.height() * 2);
    QRect titleRect(content.left(), y, content.width(), qMax(titleMaxH, titleFm.height()));
    painter->setFont(titleFont);
    painter->setPen(QColor(LibraryTheme::text()));
    const QString elidedTitle = titleFm.elidedText(title, Qt::ElideRight, content.width() * 2);
    painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, elidedTitle);

    if (!compact) {
        const QString subtitle = index.data(SubtitleRole).toString();
        QFont bodyFont = option.font;
        bodyFont.setPixelSize(13);
        QFontMetrics bodyFm(bodyFont);
        QRect subRect(content.left(),
                      rect.bottom() - pad - badgeH - 2 - subH,
                      content.width(),
                      subH);
        painter->setFont(bodyFont);
        painter->setPen(QColor(LibraryTheme::muted()));
        painter->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                          bodyFm.elidedText(subtitle, Qt::ElideRight, subRect.width()));

        const QString badge = index.data(BadgeTextRole).toString();
        if (!badge.isEmpty()) {
            QColor badgeColor = qvariant_cast<QColor>(index.data(BadgeColorRole));
            if (!badgeColor.isValid())
                badgeColor = QColor(LibraryTheme::badgeUnread());
            QFont badgeFont = option.font;
            badgeFont.setPixelSize(11);
            badgeFont.setBold(true);
            QFontMetrics bfm(badgeFont);
            const int bw = bfm.horizontalAdvance(badge) + 14;
            QRect badgeRect(content.left(), rect.bottom() - pad - badgeH, bw, badgeH);
            QPainterPath badgePath;
            badgePath.addRoundedRect(badgeRect, 9, 9);
            painter->fillPath(badgePath, badgeColor);
            painter->setFont(badgeFont);
            painter->setPen(QColor(LibraryTheme::text()));
            painter->drawText(badgeRect, Qt::AlignCenter, badge);
        }
    }
}

void LibraryCardDelegate::paintChapterRow(QPainter *painter,
                                          const QStyleOptionViewItem &option,
                                          const QModelIndex &index) const
{
    const QRect rect = option.rect.adjusted(0, 1, 0, -1);
    const bool hover = option.state & QStyle::State_MouseOver;
    const bool selected = option.state & QStyle::State_Selected;

    if (hover || selected)
        painter->fillRect(rect, QColor(LibraryTheme::cardHover()));
    else
        painter->fillRect(rect, QColor(LibraryTheme::card()));

    if (selected || hover) {
        painter->setPen(QPen(QColor(LibraryTheme::accent()), 1));
        painter->drawRect(rect.adjusted(0, 0, -1, -1));
    }

    const QString title = index.data(TitleRole).toString();
    const QString state = index.data(ChapterStateRole).toString();
    const QString pageText = index.data(ChapterPageTextRole).toString();
    QColor stateColor = qvariant_cast<QColor>(index.data(BadgeColorRole));
    if (!stateColor.isValid())
        stateColor = QColor(LibraryTheme::muted());

    QFont titleFont = option.font;
    titleFont.setPixelSize(13);
    painter->setFont(titleFont);
    painter->setPen(QColor(LibraryTheme::text()));

    QRect left = rect.adjusted(16, 0, -220, 0);
    painter->drawText(left, Qt::AlignVCenter | Qt::AlignLeft,
                      QFontMetrics(titleFont).elidedText(title, Qt::ElideRight, left.width()));

    QString rightText = state;
    if (!pageText.isEmpty())
        rightText += QStringLiteral(" · ") + pageText;

    painter->setPen(stateColor);
    QRect right = rect.adjusted(rect.width() - 220, 0, -16, 0);
    painter->drawText(right, Qt::AlignVCenter | Qt::AlignRight, rightText);
}
