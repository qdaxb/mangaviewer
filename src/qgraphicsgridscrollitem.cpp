#include "qgraphicsgridscrollitem.h"
#include <QDebug>
#include <QGraphicsPixmapItem>
#include <QPixmap>
#include <QImage>
#include <algorithm>
QGraphicsGridScrollItem::QGraphicsGridScrollItem(QGraphicsItem *parent):QGraphicsItem(parent),mShowingCells(),mShowingItems(),mCacheItems(),mVisibleSize(),mColumnCount(1),rowHeights()
{
    this->setFlag(this->ItemClipsChildrenToShape);
    mShowingCells.setTop(0);
    mShowingCells.setHeight(0);
    prepareLayout();
    mTotalItemCount=0;
    mNeedResize=true;
    mMode=Qt::SmoothTransformation;

    m_smoothScrollTimer = new QTimer(this);
    m_smoothScrollTimer->setInterval(16); // ~60fps
    connect(m_smoothScrollTimer, SIGNAL(timeout()), this, SLOT(smoothScrollTick()));

    m_smoothScrollDuration = 250;
    m_smoothScrollEnabled = true;
    m_currentScrollTop = 0;
    m_smoothScrollStartTop = 0;
    m_smoothScrollTargetTop = 0;
    m_fitWidth = true;
    m_maxWidth = 0;
    m_hPageSpacing = 0;
    m_vPageSpacing = 0;
}

void QGraphicsGridScrollItem::invalidateLayoutCache()
{
    mNeedResize = true;
    rowHeights.clear();
}

void QGraphicsGridScrollItem::setFitWidth(bool enabled)
{
    if(m_fitWidth == enabled)
        return;
    m_fitWidth = enabled;
    invalidateLayoutCache();
}

void QGraphicsGridScrollItem::setMaxWidth(int maxWidth)
{
    if(m_maxWidth == maxWidth)
        return;
    m_maxWidth = maxWidth;
    invalidateLayoutCache();
}

void QGraphicsGridScrollItem::setHorizontalPageSpacing(int pixels)
{
    if(m_hPageSpacing == pixels)
        return;
    m_hPageSpacing = pixels;
    invalidateLayoutCache();
}

void QGraphicsGridScrollItem::setVerticalPageSpacing(int pixels)
{
    if(m_vPageSpacing == pixels)
        return;
    m_vPageSpacing = pixels;
    invalidateLayoutCache();
}

int QGraphicsGridScrollItem::pageDisplayWidth(int imageWidth) const
{
    int targetWidth;
    if(m_fitWidth)
        targetWidth = mVisibleSize.width();
    else
        targetWidth = std::max(1, imageWidth);

    if(m_maxWidth > 0)
        targetWidth = std::min(targetWidth, m_maxWidth);

    return std::max(1, targetWidth);
}

int QGraphicsGridScrollItem::contentHeight() const
{
    if(mTotalItemCount <= 0)
        return 0;

    // Estimate from cached aspect ratios so smoothScrollTo() does not force-load
    // every page. Fall back to a permissive bound when the cache is empty.
    qreal avgRatio = 0;
    int known = 0;
    for(auto it = rowHeights.constBegin(); it != rowHeights.constEnd(); ++it)
    {
        avgRatio += it.value();
        known++;
    }

    int displayWidth = pageDisplayWidth(mVisibleSize.width());
    if(m_fitWidth && mColumnCount > 1)
    {
        int usableWidth = mVisibleSize.width() - m_hPageSpacing * (mColumnCount - 1);
        displayWidth = std::max(1, usableWidth / mColumnCount);
        if(m_maxWidth > 0)
            displayWidth = std::min(displayWidth, m_maxWidth);
    }

    if(known == 0)
    {
        // Permissive: allow scrolling roughly one viewport per row until ratios exist.
        return std::max(mVisibleSize.height(), 1) * mTotalItemCount;
    }

    avgRatio /= known;
    int perRow = (int)(avgRatio * displayWidth) + m_vPageSpacing;
    return std::max(0, perRow) * mTotalItemCount;
}

QRectF QGraphicsGridScrollItem::boundingRect() const
{
    return QRectF(QPointF(),this->mVisibleSize);
}


QGraphicsPixmapItem *QGraphicsGridScrollItem::itemAt(int row, int column)
{
    int index=indexOf(row,column);
    for(int i=0;i<mShowingItems.size();i++)
    {
        if(mShowingItems.at(i)->data(0).toInt()==index)
            return mShowingItems.at(i);
    }
    //    for(int i=0;i<mCacheItems.size();i++)
    //    {
    //        if(mCacheItems.at(i)->data(0).toInt()==index)
    //            return mCacheItems.at(i);
    //    }
    return NULL;
}


void QGraphicsGridScrollItem::recoveryItems()
{
    for(int i=mLoadedCells.top();i<mShowingCells.top();i++)
    {
        for(int j=0;j<mColumnCount;j++)
        {
            QGraphicsPixmapItem *item=itemAt(i,j);
            if(item!=NULL)
            {
                  item->setZValue(0);
                item->setData(2,indexOf(i,j));
                mShowingItems.removeOne(item);
                if(!mCacheItems.contains(item))
                    mCacheItems.append(item);
            }
        }
    }
    for(int i=mShowingCells.bottom()+1;i<=mLoadedCells.bottom();i++)
    {
        for(int j=0;j<mColumnCount;j++)
        {
            QGraphicsPixmapItem *item=itemAt(i,j);
            if(item!=NULL)
            {
                 item->setZValue(0);
                item->setData(2,indexOf(i,j));
                mShowingItems.removeOne(item);
                if(!mCacheItems.contains(item))
                mCacheItems.append(item);
            }
        }
    }
}

QPoint QGraphicsGridScrollItem::pointOf(int index)
{
    int row=0;
    int column=0;
    row=index/mColumnCount;
    if(mLayoutMethod.testFlag(RIGHT_TO_LEFT))
    {
        column=index%mColumnCount;
    }
    else
    {
        column=index-index%mColumnCount;
    }
    return QPoint(row,column);
}

QImage *QGraphicsGridScrollItem::getImage(int index)
{
    if(mImages.contains(index))
        return mImages[index];
    else
    {
        emit onLoadImage(index);
    }
    if(mImages.contains(index))
        return mImages[index];
    return NULL;
}

QSize QGraphicsGridScrollItem::currentItemSize()
{
    if(mTotalItemCount==0)
        return mVisibleSize.isEmpty() ? QSize(1,1) : mVisibleSize;

    QGraphicsPixmapItem *item=getOrCreateItemAt(mShowingCells.top(),0);
    QSize size=item->boundingRect().size().toSize();
    if(size.width()==0)
        return mVisibleSize.isEmpty() ? QSize(1,1) : mVisibleSize;
    return size;
}


void QGraphicsGridScrollItem::placeToCell(QGraphicsPixmapItem *item, int row, int column)
{
    Q_ASSERT(0);
}


void QGraphicsGridScrollItem::createShowingItems()
{
    for(int row=mShowingCells.top();row<=mShowingCells.bottom();row++)
    {
        for(int j=0;j<mColumnCount;j++)
        {
            int column=mLayoutMethod.testFlag(RIGHT_TO_LEFT)?mColumnCount-j:j;
            QGraphicsPixmapItem *item=getOrCreateItemAt(row,column);
            if(item->data(1).toInt()==1||mNeedResize)
            {
                QImage *image=getImage(indexOf(row,column));
                if(image==NULL||image->isNull())
                {

                    image=new QImage(QSize(this->mVisibleSize.width(),1),QImage::Format_RGB16);
                }
                int targetWidth=pageDisplayWidth(image->width());
                if(mMode==Qt::SmoothTransformation)
                    item->setPixmap(QPixmap::fromImage(*image).scaledToWidth(targetWidth,Qt::SmoothTransformation));
                else
                    item->setPixmap(QPixmap::fromImage(*image));
                item->setData(1,0);
            }
        }
    }
    needLayout=false;
    mNeedResize=false;
}

int QGraphicsGridScrollItem::currentImageIndex()
{
    return indexOf(mShowingCells.top(),0);
}

QGraphicsPixmapItem *QGraphicsGridScrollItem::getCachedItem()
{
    if(mCacheItems.empty())
     {

        QGraphicsPixmapItem *item=new QGraphicsPixmapItem(this);
        return item;
    }
    else
    {
        QGraphicsPixmapItem *item=mCacheItems.first();
        emit onUnloadImage(item->data(2).toInt());
        mImages.remove(item->data(2).toInt());
        mCacheItems.removeFirst();
        return item;
    }
}


QGraphicsPixmapItem *QGraphicsGridScrollItem::getOrCreateItemAt(int row, int column)
{
    QGraphicsPixmapItem *item=itemAt(row,column);
    if(item!=NULL)
    {

        return item;
    }
    else
    {
        item=getCachedItem();
        //placeToCell(item,row,column);
        item->setData(1,1);
        item->setData(0,indexOf(row,column));
        mShowingItems.append(item);
        return item;
    }
}


void QGraphicsGridScrollItem::itemWidthTo(QGraphicsPixmapItem *item, int width)
{
    qreal itemWidth=item->boundingRect().width();
    if(itemWidth==0)
        return;
    item->setScale(width/itemWidth);
}

void QGraphicsGridScrollItem::calucatePosition()
{
    int row=mShowingCells.top();
    mShowingCells.setBottom(row);
    int height=rowHeight(row);
    mScrollArea.setHeight(height);
    row--;

    if(row<0&&mScrollArea.top()>0)
    {
        mScrollArea.setTop(0);
    }
    //make area.top<0 and remove bottom invisible cells
    while(((mScrollArea.top()>0) && (row >= 0)))
    {
        int height=rowHeight(row);
        if(mScrollArea.top()>mVisibleSize.height())
        {
            mShowingCells.setBottom(mShowingCells.top()-1);
            mScrollArea.setBottom(mScrollArea.top());
        }
        mScrollArea.setTop(mScrollArea.top()-height);
        mShowingCells.setTop(row);
        row--;
    }
    row=mShowingCells.bottom()+1;
    //make area.bottom>scrollarea.height and remove top invisible cells
    while(mScrollArea.bottom()<mVisibleSize.height() && (row<mTotalItemCount))
    {
        int height=rowHeight(row);
        if(mScrollArea.bottom()<0 && mShowingCells.height()>0)
        {
            mShowingCells.setTop(mShowingCells.bottom()+1);
            mScrollArea.setTop(mScrollArea.bottom());
        }
        mScrollArea.setBottom(mScrollArea.bottom()+height);
        mShowingCells.setBottom(row);
        row++;
    }
    if(row==mTotalItemCount&&mScrollArea.bottom()<mVisibleSize.height())
    {
        if(mScrollArea.height()<mVisibleSize.height())
            mScrollArea.moveTop((mVisibleSize.height()-mScrollArea.height())/2);
        mScrollArea.moveBottom(mVisibleSize.height());
        row=mShowingCells.top()-1;
        while((mScrollArea.top()>0) && (row >= 0))
        {
            int height=rowHeight(row);
            mScrollArea.setTop(mScrollArea.top()-height);
            mShowingCells.setTop(row);
            row--;
        }
    }

}

int QGraphicsGridScrollItem::indexOf(int row, int column)
{
    if(mLayoutMethod.testFlag(RIGHT_TO_LEFT))
        return (row+1)*mColumnCount-column;
    else
        return row*mColumnCount+column;
}

int QGraphicsGridScrollItem::indexOf(QPoint point)
{
    return indexOf(point.x(),point.y());
}

void QGraphicsGridScrollItem::layout()
{
    int xpos,ypos;
    //xpos=mOffset.x();
    ypos=mScrollArea.top();
    int hSpacing = (mColumnCount > 1) ? m_hPageSpacing : 0;
    int usableWidth = mVisibleSize.width() - hSpacing * std::max(0, mColumnCount - 1);
    int columnWidth = mColumnCount > 0 ? usableWidth / mColumnCount : mVisibleSize.width();
    for(int i=mShowingCells.top();i<=mShowingCells.bottom();i++)
    {
        for(int j=0;j<mColumnCount;j++)
        {
            int column=mLayoutMethod.testFlag(RIGHT_TO_LEFT)?mColumnCount-j:j;
            xpos=column*(columnWidth + hSpacing);
            QGraphicsPixmapItem *item=getOrCreateItemAt(i,j);

            if(item==NULL)
            {
                qDebug()<<"error getting item!";
                continue;
            }
            item->setZValue(1);
            //item->setOpacity(0.4);
            item->setPos(xpos,ypos);
            int targetWidth=pageDisplayWidth((int)item->boundingRect().width());
            // When fitWidth is false the pixmap may still be native-sized; scale to target.
            // When fitWidth is true / SmoothTransformation already baked the size, scale ~1.
            itemWidthTo(item, targetWidth);
        }
        ypos+=rowHeight(i);
    }
}


void QGraphicsGridScrollItem::setImage( int index,QImage *image)
{
    mImages[index]=image;
}

void QGraphicsGridScrollItem::updateView()
{

    if(mTotalItemCount==0)
        return;
    calucatePosition();
    createShowingItems();
    layout();
    recoveryItems();
    mLoadedCells=mShowingCells;
}

void QGraphicsGridScrollItem::clear()
{
    if(m_smoothScrollTimer && m_smoothScrollTimer->isActive())
        m_smoothScrollTimer->stop();
    m_currentScrollTop = 0;
    m_smoothScrollStartTop = 0;
    m_smoothScrollTargetTop = 0;

    QList<QGraphicsItem *> items=this->childItems();
    for(int i=0;i<items.size();i++)
    {
        delete items.at(i);
    }

    mImages.clear();
    rowHeights.clear();
    mShowingItems.clear();
    mCacheItems.clear();
    mTotalItemCount=0;
}

void QGraphicsGridScrollItem::clearImage()
{
    mImages.clear();
}


void QGraphicsGridScrollItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
}

void QGraphicsGridScrollItem::scrollToCell(int row, int column, int offsetx, int offsety)
{
    if(m_smoothScrollTimer && m_smoothScrollTimer->isActive())
        m_smoothScrollTimer->stop();
    row=std::max(row,0);
    row=std::min(row,mTotalItemCount/mColumnCount-1);
    mShowingCells.setTop(row);
    mShowingCells.setHeight(0);
    prepareLayout();
    mScrollArea.setLeft(offsetx);
    mScrollArea.setTop(offsety);
    m_currentScrollTop = offsety;
    m_smoothScrollStartTop = offsety;
    m_smoothScrollTargetTop = offsety;
    //recoveryItems();
}

void QGraphicsGridScrollItem::scrollBy(int offsetx, int offsety)
{
    if(m_smoothScrollTimer && m_smoothScrollTimer->isActive())
        m_smoothScrollTimer->stop();

    mScrollArea.setLeft(mScrollArea.left()+offsetx);
    mScrollArea.setTop(mScrollArea.top()+offsety);
    m_currentScrollTop = mScrollArea.top();
}

void QGraphicsGridScrollItem::smoothScrollTo(int targetTop, int durationMs)
{
    // Stop any running animation
    if(m_smoothScrollTimer->isActive())
        m_smoothScrollTimer->stop();

    // This scroll model uses negative tops when content moves up (user scrolls down).
    // Clamp to valid content bounds: [-max(0, contentHeight-visibleHeight), 0].
    int maxOffset = std::max(0, contentHeight() - mVisibleSize.height());
    int minTop = -maxOffset;
    int maxTop = 0;
    if(targetTop < minTop)
        targetTop = minTop;
    if(targetTop > maxTop)
        targetTop = maxTop;

    m_smoothScrollStartTop = m_currentScrollTop;
    m_smoothScrollTargetTop = targetTop;
    m_smoothScrollDuration = durationMs > 0 ? durationMs : 250;
    m_smoothScrollElapsed.start();
    m_smoothScrollTimer->start();
}

void QGraphicsGridScrollItem::smoothScrollBy(int offsety, int durationMs)
{
    smoothScrollTo((int)m_currentScrollTop + offsety, durationMs);
}

qreal QGraphicsGridScrollItem::easeOutQuad(qreal t)
{
    // t in [0,1], returns eased value in [0,1]
    return t * (2 - t);
}

void QGraphicsGridScrollItem::smoothScrollTick()
{
    qreal elapsed = m_smoothScrollElapsed.elapsed(); // ms
    qreal t = qMin(elapsed / m_smoothScrollDuration, (qreal)1.0);
    qreal eased = easeOutQuad(t);

    qreal currentTop = m_smoothScrollStartTop + (m_smoothScrollTargetTop - m_smoothScrollStartTop) * eased;
    m_currentScrollTop = currentTop;

    // Apply to the scroll area
    mScrollArea.setTop((int)currentTop);
    updateView();

    if(t >= 1.0)
    {
        m_smoothScrollTimer->stop();
        m_currentScrollTop = m_smoothScrollTargetTop;
        mScrollArea.setTop(m_smoothScrollTargetTop);
        updateView();
    }
}

QRect QGraphicsGridScrollItem::showingItemRect()
{
    return mScrollArea;
}

bool QGraphicsGridScrollItem::isReachBottom()
{
    // After calucatePosition()/layout, mScrollArea covers the showing rows.
    // Qt's QRect::bottom() is inclusive (top+height-1). When the last row's
    // bottom edge is at or above the viewport bottom, we cannot scroll further.
    return mScrollArea.bottom() <= mVisibleSize.height();
}

int QGraphicsGridScrollItem::progressRow()
{
    if(mTotalItemCount <= 0)
        return 0;

    // Not at end-of-scroll: keep the existing top-row page-counter behavior.
    bool lastRowVisible = mShowingCells.bottom() >= mTotalItemCount - 1;
    if(!lastRowVisible || !isReachBottom())
        return currentRow();

    // Short last page: earlier rows are pulled into view so the top row is
    // N-1 while the last page is fully on screen. Report the last non-empty
    // visible row (skip split-page companion cells with height 0).
    for(int row = mShowingCells.bottom(); row >= mShowingCells.top(); --row)
    {
        if(rowHeight(row) > 0)
            return row;
    }
    return currentRow();
}

int QGraphicsGridScrollItem::rowHeight(int row)
{
    {
        qreal height=0;
        int imageWidthForRatio=0;


        for(int i=0;i<mColumnCount;i++)
        {
            int column=mLayoutMethod.testFlag(RIGHT_TO_LEFT)?mColumnCount-i:i;
            QImage *image=getImage(indexOf(row,column));
            if(image==NULL||image->isNull())
            {
                height=0;
                imageWidthForRatio=0;
                break;
            }

            qreal ratio=((qreal)image->height()/std::max(1, image->width()));
            height=std::max(ratio,(qreal)0);
            imageWidthForRatio=image->width();
        }
        rowHeights[row]=height;
        if(height <= 0)
            return 0;
        int displayWidth=pageDisplayWidth(imageWidthForRatio > 0 ? imageWidthForRatio : mVisibleSize.width());
        // For multi-column fit-width, each column uses a share of the view (minus h spacing).
        if(m_fitWidth && mColumnCount > 1)
        {
            int hSpacing = m_hPageSpacing;
            int usableWidth = mVisibleSize.width() - hSpacing * (mColumnCount - 1);
            int columnWidth = usableWidth / mColumnCount;
            displayWidth = columnWidth;
            if(m_maxWidth > 0)
                displayWidth = std::min(displayWidth, m_maxWidth);
            displayWidth = std::max(1, displayWidth);
        }
        return (int)(height*displayWidth) + m_vPageSpacing;
    }
}
