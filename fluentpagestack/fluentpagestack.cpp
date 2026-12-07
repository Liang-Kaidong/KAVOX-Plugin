// Author: Kaydon
// Copyright (c) 2026 Kaydon.
//
// Fluent 风格页面栈实现文件
// 依赖同目录的 fluentpagestack.h, 每个页面都拥有独立的滚动区域
// 滚动条覆盖在页面边缘并按需展开
#include "fluentpagestack.h"

#include <QEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {
// 单个页面的滚动区域, 负责摆放两条悬浮滚动条
class PageArea : public QScrollArea
{
public:
    // 构造函数, 创建两条悬浮滚动条并接入事件过滤
    explicit PageArea(FluentPageStack *owner)
        : owner(owner)
    {
        setFrameShape(QFrame::NoFrame); // 不绘制滚动区域的边框
        setWidgetResizable(true); // 页面内容随视口尺寸变化
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 隐藏原生竖向滚动条
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // 隐藏原生横向滚动条
        viewport()->installEventFilter(this); // 监听视口的尺寸和显示事件
        // 外观参数变化时重新应用样式并刷新几何
        connect(owner, &FluentPageStack::scrollBarAppearanceChanged, this, [this]
        {
            applyStyle(verticalBar); // 刷新竖向滚动条样式
            applyStyle(horizontalBar); // 刷新横向滚动条样式
            updateBars(); // 重新摆放两条滚动条
        });
        initBar(verticalBar, Qt::Vertical, verticalScrollBar()); // 初始化竖向悬浮条
        initBar(horizontalBar, Qt::Horizontal, horizontalScrollBar()); // 初始化横向悬浮条
    }

    // 根据页面尺寸和外观属性重新摆放两条悬浮滚动条
    void updateBars()
    {
        // 判断单个方向的滚动条是否需要显示, 始终显示或有可滚动内容时返回 true
        const auto shouldShowBar = [this](const Bar &bar)
        {
            QString orientationName; // 属性名后缀, 区分竖向与横向策略
            if (bar.overlayScrollBar->orientation() == Qt::Vertical) {
                orientationName = QStringLiteral("vertical"); // 竖向策略属性后缀
            } else {
                orientationName = QStringLiteral("horizontal"); // 横向策略属性后缀
            }
            // 按拼接出的属性名读取策略
            const auto policy = owner->property(qPrintable(orientationName + QStringLiteral("ScrollBarPolicy")))
                                    .value<Qt::ScrollBarPolicy>();
            // 始终显示时直接返回 true, 按需显示时检查是否存在可滚动范围
            return policy == Qt::ScrollBarAlwaysOn ||
                   (policy == Qt::ScrollBarAsNeeded && bar.nativeScrollBar->maximum() > bar.nativeScrollBar->minimum());
        };
        const bool showVertical = shouldShowBar(verticalBar); // 竖向滚动条是否需要显示
        const bool showHorizontal = shouldShowBar(horizontalBar); // 横向滚动条是否需要显示
        const int overlayHitWidth = expandedThickness() + 6; // 悬浮条的命中区域宽度
        // 统一边距控制滚动条与页面侧边的距离, 限制在 0 到 40 像素避免占满视口
        const int uniformInset = qBound(0, owner->property("scrollBarInset").toInt(), 40);
        // 读取四个方向的端点边距, 属性值为 -1 时沿用统一边距
        const int leftMargin = resolveEndMargin(owner->property("horizontalScrollBarLeftMargin").toInt(), uniformInset); // 横向滚动条左端边距
        const int topMargin = resolveEndMargin(owner->property("verticalScrollBarTopMargin").toInt(), uniformInset); // 竖向滚动条顶端边距
        const int rightMargin = resolveEndMargin(owner->property("horizontalScrollBarRightMargin").toInt(), uniformInset); // 横向滚动条右端边距
        const int bottomMargin = resolveEndMargin(owner->property("verticalScrollBarBottomMargin").toInt(), uniformInset); // 竖向滚动条底端边距
        const int width = viewport()->width(); // 视口宽度
        const int height = viewport()->height(); // 视口高度

        sync(verticalBar, height); // 同步竖向滚动条的范围与数值
        sync(horizontalBar, width); // 同步横向滚动条的范围与数值

        int verticalReduction = 0; // 横向滚动条可见时为竖向滚动条预留的空间
        if (showHorizontal == true) {
            verticalReduction = overlayHitWidth; // 预留横向滚动条占据的高度
        }
        int horizontalReduction = 0; // 竖向滚动条可见时为横向滚动条预留的空间
        if (showVertical == true) {
            horizontalReduction = overlayHitWidth; // 预留竖向滚动条占据的宽度
        }

        // 竖向滚动条贴页面右侧, 与侧边的距离只由 scrollBarInset 决定
        verticalBar.overlayScrollBar->setGeometry(qMax(0, width - uniformInset - overlayHitWidth), topMargin,
                                                  qMin(overlayHitWidth, width),
                                                  qMax(0, height - topMargin - bottomMargin - verticalReduction));
        // 横向滚动条贴页面底部, 与侧边的距离只由 scrollBarInset 决定
        horizontalBar.overlayScrollBar->setGeometry(leftMargin, qMax(0, height - uniformInset - overlayHitWidth),
                                                    qMax(0, width - leftMargin - rightMargin - horizontalReduction),
                                                    qMin(overlayHitWidth, height));
        verticalBar.overlayScrollBar->setVisible(showVertical); // 按策略显示或隐藏竖向滚动条
        horizontalBar.overlayScrollBar->setVisible(showHorizontal); // 按策略显示或隐藏横向滚动条
        verticalBar.overlayScrollBar->raise(); // 保持竖向滚动条位于页面内容之上
        horizontalBar.overlayScrollBar->raise(); // 保持横向滚动条位于页面内容之上
    }

protected:
    // 事件过滤器, 处理视口变化与滚动条悬停
    bool eventFilter(QObject *object, QEvent *event) override
    {
        // 视口尺寸变化或显示时排队重排滚动条
        if (object == viewport() &&
            (event->type() == QEvent::Resize || event->type() == QEvent::Show ||
             event->type() == QEvent::ChildAdded)) {
            QMetaObject::invokeMethod(this, [this]
            {
                updateBars(); // 排队重排滚动条
            }, Qt::QueuedConnection);
        }
        // 鼠标进入离开滚动条或滚动条隐藏时刷新悬停样式
        if (event->type() == QEvent::Enter || event->type() == QEvent::Leave ||
            event->type() == QEvent::Hide) {
            for (Bar *bar : {&verticalBar, &horizontalBar}) {
                if (object == bar->overlayScrollBar) {
                    bar->hovered = event->type() == QEvent::Enter; // 记录当前悬停状态
                    applyStyle(*bar); // 按新状态重新生成样式表
                }
            }
        }
        return QScrollArea::eventFilter(object, event); // 交回基类继续处理
    }

private:
    // 一条滚动条的原生条与悬浮条
    struct Bar
    {
        QScrollBar *nativeScrollBar = nullptr; // 滚动区域自带的原生条
        QScrollBar *overlayScrollBar = nullptr; // 覆盖在页面上的悬浮条
        bool hovered = false; // 鼠标是否位于悬浮条上
    };

    // 解析单个方向的端点边距, -1 表示沿用统一边距, 其余值限制下限为 0
    static int resolveEndMargin(int margin, int uniformInset)
    {
        if (margin == -1) {
            return uniformInset; // 沿用统一边距
        }
        return qMax(0, margin); // 负值统一修正为 0
    }

    // 初始化一条悬浮滚动条并连接数值同步
    void initBar(Bar &bar, Qt::Orientation orientation, QScrollBar *native)
    {
        bar.nativeScrollBar = native; // 保存原生条指针
        bar.overlayScrollBar = new QScrollBar(orientation, viewport()); // 创建悬浮条
        // 按方向设置对象名, 便于外部样式表精确匹配
        if (orientation == Qt::Vertical) {
            bar.overlayScrollBar->setObjectName(QStringLiteral("floatingVerticalScrollBar"));
        } else {
            bar.overlayScrollBar->setObjectName(QStringLiteral("floatingHorizontalScrollBar"));
        }
        // 按方向设置无障碍名称
        if (orientation == Qt::Vertical) {
            bar.overlayScrollBar->setAccessibleName(FluentPageStack::tr("Vertical scroll bar"));
        } else {
            bar.overlayScrollBar->setAccessibleName(FluentPageStack::tr("Horizontal scroll bar"));
        }
        bar.overlayScrollBar->setFocusPolicy(Qt::NoFocus); // 悬浮条不参与键盘焦点
        bar.overlayScrollBar->hide(); // 初始隐藏, 由 updateBars 按策略显示
        applyStyle(bar); // 应用初始样式
        bar.overlayScrollBar->installEventFilter(this); // 监听悬停事件
        // 原生条范围变化时排队重排悬浮条
        connect(native, &QScrollBar::rangeChanged, this, [this]
        {
            updateBars(); // 范围变化后排队重排悬浮条
        }, Qt::QueuedConnection);
        // 原生条数值变化时同步到悬浮条
        connect(native, &QScrollBar::valueChanged, bar.overlayScrollBar, &QScrollBar::setValue);
        // 悬浮条数值变化时同步回原生条
        connect(bar.overlayScrollBar, &QScrollBar::valueChanged, native, &QScrollBar::setValue);
    }

    // 把原生条的范围和数值同步到悬浮条
    static void sync(const Bar &bar, int pageStep)
    {
        const QSignalBlocker blocker(bar.overlayScrollBar); // 屏蔽回写信号避免循环
        bar.overlayScrollBar->setRange(bar.nativeScrollBar->minimum(), bar.nativeScrollBar->maximum()); // 同步范围
        bar.overlayScrollBar->setPageStep(pageStep); // 设置页步长
        bar.overlayScrollBar->setSingleStep(bar.nativeScrollBar->singleStep()); // 同步单步长
        bar.overlayScrollBar->setValue(bar.nativeScrollBar->value()); // 同步当前值
    }

    // 读取并限制展开厚度
    int expandedThickness() const
    {
        return qBound(4, owner->property("expandedThickness").toInt(), 32);
    }

    // 构造悬浮滚动条的完整样式表
    QString buildOverlayStyleSheet(const Bar &bar) const
    {
        const bool vertical = bar.overlayScrollBar->orientation() == Qt::Vertical; // 当前是否为竖向条
        QString customStyleSheet; // 调用方追加的附加样式表
        if (vertical == true) {
            customStyleSheet = owner->property("verticalScrollBarStyleSheet").toString(); // 读取竖向附加样式
        } else {
            customStyleSheet = owner->property("horizontalScrollBarStyleSheet").toString(); // 读取横向附加样式
        }
        const int expanded = expandedThickness(); // 展开厚度
        int thickness = 0; // 当前实际绘制厚度
        if (bar.hovered == true) {
            thickness = expanded; // 悬停时使用展开厚度
        } else {
            thickness = qBound(2, owner->property("compactThickness").toInt(), expanded); // 未悬停时使用紧凑厚度
        }
        const int padding = expanded + 3 - thickness; // 滑块在轨道内的留白
        QString handleMargin; // 滑块的四边 margin
        if (vertical == true) {
            handleMargin = QStringLiteral("0 3px 0 %1px").arg(padding); // 竖向条左右留白
        } else {
            handleMargin = QStringLiteral("%1px 0 3px 0").arg(padding); // 横向条上下留白
        }
        const QColor thumbColorValue = owner->property("scrollBarThumbColor").value<QColor>(); // 滑块颜色
        const QColor trackColorValue = owner->property("scrollBarTrackColor").value<QColor>(); // 轨道颜色
        QString thumbColorExpression; // 滑块颜色的样式表表达式
        if (thumbColorValue.isValid() == true) {
            thumbColorExpression = thumbColorValue.name(QColor::HexArgb); // 使用调用方颜色
        } else {
            thumbColorExpression = QStringLiteral("palette(mid)"); // 回退到调色板颜色
        }
        QString trackColorExpression; // 轨道颜色的样式表表达式
        if (trackColorValue.isValid() == true) {
            trackColorExpression = trackColorValue.name(QColor::HexArgb); // 使用调用方颜色
        } else {
            trackColorExpression = QStringLiteral("palette(alternate-base)"); // 回退到调色板颜色
        }
        QString backgroundExpression; // 悬浮条背景表达式
        if (bar.hovered == true) {
            backgroundExpression = trackColorExpression; // 悬停时显示轨道底色
        } else {
            backgroundExpression = QStringLiteral("transparent"); // 未悬停时背景透明
        }
        QString minimumLengthStyle; // 滑块最小长度约束
        if (vertical == true) {
            minimumLengthStyle = QStringLiteral("min-height: 26px;"); // 竖向条约束高度
        } else {
            minimumLengthStyle = QStringLiteral("min-width: 26px;"); // 横向条约束宽度
        }
        const QString styleSheet = QStringLiteral(
            "QScrollBar { background: %1; border: none; margin: 0; border-radius: %2px; }"
            "QScrollBar::handle { background: %3; margin: %4; border-radius: %5px; %6 }"
            "QScrollBar::handle:pressed { background: palette(dark); }"
            "QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }"
            "QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }")
            .arg(backgroundExpression) // 填入背景表达式
            .arg((expanded + 6) / 2) // 填入悬浮条圆角
            .arg(thumbColorExpression, handleMargin) // 填入滑块颜色和留白
            .arg(thickness / 2) // 填入滑块圆角
            .arg(minimumLengthStyle); // 填入滑块最小长度约束
        return styleSheet + QLatin1Char('\n') + customStyleSheet; // 拼接附加样式表
    }

    // 应用悬浮滚动条样式
    void applyStyle(const Bar &bar)
    {
        bar.overlayScrollBar->setStyleSheet(buildOverlayStyleSheet(bar)); // 设置生成的样式表
    }

    FluentPageStack *owner = nullptr; // 所属的页面栈控件
    Bar verticalBar; // 竖向滚动条
    Bar horizontalBar; // 横向滚动条
};
}

FluentPageStack::FluentPageStack(QWidget *parent)
    : QWidget(parent), stackedWidget(new QStackedWidget(this))
{
    auto *layout = new QVBoxLayout(this); // 创建根布局
    layout->setContentsMargins(0, 0, 0, 0); // 去掉布局四周留白
    stackedWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored); // 让页面栈忽略尺寸提示
    layout->addWidget(stackedWidget); // 把页面栈放入根布局
    // 页面栈切换时向外转发当前索引变化
    connect(stackedWidget, &QStackedWidget::currentChanged, this, &FluentPageStack::currentChanged);
}

int FluentPageStack::addWidget(QWidget *page)
{
    return insertWidget(count(), page); // 追加到末尾
}

int FluentPageStack::insertWidget(int index, QWidget *page)
{
    // 拒绝空页面, 自身以及自身的祖先控件
    if (page == nullptr || page == this || page->isAncestorOf(this)) {
        return -1;
    }
    const int existing = indexOf(page); // 查询页面是否已存在
    if (existing >= 0) {
        return existing; // 已存在时直接返回原索引
    }

    auto *area = new PageArea(this); // 为页面创建独立的滚动区域
    area->setWidget(page); // 把页面放入滚动区域
    const int inserted = stackedWidget->insertWidget(index, area); // 插入滚动区域
    area->updateBars(); // 立即摆放悬浮滚动条
    return inserted; // 返回插入位置
}

void FluentPageStack::removeWidget(QWidget *page)
{
    const int index = indexOf(page); // 查询页面索引
    if (index < 0) {
        return; // 页面不存在时直接返回
    }
    auto *area = static_cast<PageArea *>(stackedWidget->widget(index)); // 取出滚动区域
    area->takeWidget(); // 把页面从滚动区域中取出
    stackedWidget->removeWidget(area); // 从页面栈移除滚动区域
    area->deleteLater(); // 延迟销毁滚动区域
    page->hide(); // 隐藏页面
    page->setParent(this); // 把页面交还给本控件
}

QWidget *FluentPageStack::widget(int index) const
{
    auto *area = static_cast<PageArea *>(stackedWidget->widget(index)); // 取出滚动区域
    if (area == nullptr) {
        return nullptr; // 索引无效时返回空
    }
    return area->widget(); // 返回滚动区域中的页面
}

// 返回当前页面
QWidget *FluentPageStack::currentWidget() const
{
    return widget(currentIndex()); // 按当前索引取出页面
}

// 返回页面总数
int FluentPageStack::count() const
{
    return stackedWidget->count(); // 转发到内部页面栈
}

// 返回当前页面索引
int FluentPageStack::currentIndex() const
{
    return stackedWidget->currentIndex(); // 转发到内部页面栈
}

// 返回建议尺寸
QSize FluentPageStack::sizeHint() const
{
    return {480, 320}; // 提供默认页面栈尺寸
}

// 返回最小建议尺寸
QSize FluentPageStack::minimumSizeHint() const
{
    return {0, 0}; // 允许压缩到任意尺寸
}

int FluentPageStack::indexOf(QWidget *page) const
{
    if (page == nullptr) {
        return -1; // 空页面返回无效索引
    }
    for (int index = 0; index < count(); ++index) {
        if (widget(index) == page) {
            return index; // 找到页面时返回索引
        }
    }
    return -1; // 未找到时返回无效索引
}

void FluentPageStack::setCurrentIndex(int index)
{
    stackedWidget->setCurrentIndex(index); // 转发到内部页面栈
}

void FluentPageStack::setCurrentWidget(QWidget *page)
{
    const int index = indexOf(page); // 查询页面索引
    if (index >= 0) {
        setCurrentIndex(index); // 找到页面时切换
    }
}
