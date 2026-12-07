// Author: Kaydon
// Copyright (c) 2026 Kaydon.
#ifndef FLUENTPAGESTACK_H
#define FLUENTPAGESTACK_H

#include <QColor>
#include <QWidget>

#if defined(FLUENTPAGESTACK_LIBRARY)
#  define FLUENTPAGESTACK_EXPORT Q_DECL_EXPORT
#else
#  define FLUENTPAGESTACK_EXPORT Q_DECL_IMPORT
#endif

class QStackedWidget;

// 页面栈控件, 每个页面拥有独立的滚动区域, 滚动条悬浮在页面边缘并按需展开
class FLUENTPAGESTACK_EXPORT FluentPageStack : public QWidget
{
    Q_OBJECT
    // 当前页面索引, 不写入 Designer 的属性存储
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged STORED false)
    // 竖向滚动条显示策略
    Q_PROPERTY(Qt::ScrollBarPolicy verticalScrollBarPolicy MEMBER verticalPolicy NOTIFY scrollBarAppearanceChanged)
    // 横向滚动条显示策略
    Q_PROPERTY(Qt::ScrollBarPolicy horizontalScrollBarPolicy MEMBER horizontalPolicy NOTIFY scrollBarAppearanceChanged)
    // 滚动条未悬停时的厚度
    Q_PROPERTY(int compactThickness MEMBER compactThickness NOTIFY scrollBarAppearanceChanged)
    // 滚动条悬停时展开的厚度
    Q_PROPERTY(int expandedThickness MEMBER expandedThickness NOTIFY scrollBarAppearanceChanged)
    // 滚动条与页面侧边的距离
    Q_PROPERTY(int scrollBarInset MEMBER inset NOTIFY scrollBarAppearanceChanged)
    // 竖向滚动条顶端与页面顶端的距离, -1 表示沿用 scrollBarInset
    Q_PROPERTY(int verticalScrollBarTopMargin MEMBER verticalTopMargin NOTIFY scrollBarAppearanceChanged)
    // 竖向滚动条底端与页面底端的距离, -1 表示沿用 scrollBarInset
    Q_PROPERTY(int verticalScrollBarBottomMargin MEMBER verticalBottomMargin NOTIFY scrollBarAppearanceChanged)
    // 横向滚动条左端与页面左端的距离, -1 表示沿用 scrollBarInset
    Q_PROPERTY(int horizontalScrollBarLeftMargin MEMBER horizontalLeftMargin NOTIFY scrollBarAppearanceChanged)
    // 横向滚动条右端与页面右端的距离, -1 表示沿用 scrollBarInset
    Q_PROPERTY(int horizontalScrollBarRightMargin MEMBER horizontalRightMargin NOTIFY scrollBarAppearanceChanged)
    // 滚动条滑块颜色
    Q_PROPERTY(QColor scrollBarThumbColor MEMBER thumbColor NOTIFY scrollBarAppearanceChanged)
    // 滚动条轨道颜色
    Q_PROPERTY(QColor scrollBarTrackColor MEMBER trackColor NOTIFY scrollBarAppearanceChanged)
    // 竖向滚动条的附加样式表
    Q_PROPERTY(QString verticalScrollBarStyleSheet MEMBER verticalStyleSheet NOTIFY scrollBarAppearanceChanged)
    // 横向滚动条的附加样式表
    Q_PROPERTY(QString horizontalScrollBarStyleSheet MEMBER horizontalStyleSheet NOTIFY scrollBarAppearanceChanged)

public:
    // 构造函数, 建立内部页面栈和布局
    explicit FluentPageStack(QWidget *parent = nullptr);
    // 在末尾追加页面, 返回页面索引
    Q_INVOKABLE int addWidget(QWidget *page);
    // 在指定位置插入页面, 返回页面索引
    int insertWidget(int index, QWidget *page);
    // 移除指定页面但不销毁
    void removeWidget(QWidget *page);
    // 返回指定索引处的页面
    QWidget *widget(int index) const;
    // 返回当前页面
    QWidget *currentWidget() const;
    // 返回指定页面所在的索引
    int indexOf(QWidget *page) const;
    // 返回页面总数
    int count() const;
    // 返回当前页面索引
    int currentIndex() const;
    // 返回建议尺寸
    QSize sizeHint() const override;
    // 返回最小建议尺寸
    QSize minimumSizeHint() const override;

public slots:
    // 切换到指定索引的页面
    void setCurrentIndex(int index);
    // 切换到指定页面
    void setCurrentWidget(QWidget *page);

signals:
    // 当前页面索引发生变化
    void currentChanged(int index);
    // 滚动条外观或几何参数发生变化
    void scrollBarAppearanceChanged();

private:
    QStackedWidget *stackedWidget = nullptr; // 内部页面栈
    Qt::ScrollBarPolicy verticalPolicy = Qt::ScrollBarAsNeeded; // 竖向滚动条显示策略
    Qt::ScrollBarPolicy horizontalPolicy = Qt::ScrollBarAsNeeded; // 横向滚动条显示策略
    int compactThickness = 4; // 滚动条未悬停时的厚度
    int expandedThickness = 10; // 滚动条悬停时展开的厚度
    int inset = 3; // 滚动条与页面侧边的距离
    int verticalTopMargin = -1; // 竖向滚动条顶端边距, -1 表示沿用统一边距
    int verticalBottomMargin = -1; // 竖向滚动条底端边距, -1 表示沿用统一边距
    int horizontalLeftMargin = -1; // 横向滚动条左端边距, -1 表示沿用统一边距
    int horizontalRightMargin = -1; // 横向滚动条右端边距, -1 表示沿用统一边距
    QColor thumbColor; // 滚动条滑块颜色
    QColor trackColor; // 滚动条轨道颜色
    QString verticalStyleSheet; // 竖向滚动条的附加样式表
    QString horizontalStyleSheet; // 横向滚动条的附加样式表
};

#endif // FLUENTPAGESTACK_H
