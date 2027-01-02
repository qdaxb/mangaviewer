#ifndef LIBRARYCARDDELEGATE_H
#define LIBRARYCARDDELEGATE_H

#include <QStyledItemDelegate>

class LibraryCardDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    enum Roles {
        CoverRole = Qt::UserRole + 1,
        TitleRole,
        SubtitleRole,
        BadgeTextRole,
        BadgeColorRole,
        PathRole,
        ChapterStateRole,
        ChapterPageTextRole,
        KindRole // 0 = series card, 1 = recent card, 2 = chapter row
    };

    explicit LibraryCardDelegate(QObject *parent = 0);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const Q_DECL_OVERRIDE;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const Q_DECL_OVERRIDE;

private:
    void paintSeriesCard(QPainter *painter, const QStyleOptionViewItem &option,
                         const QModelIndex &index, bool compact) const;
    void paintChapterRow(QPainter *painter, const QStyleOptionViewItem &option,
                         const QModelIndex &index) const;
};

#endif // LIBRARYCARDDELEGATE_H
