// Author: Kaydon
// Copyright (c) 2026 Kaydon.
// Fluent 标签页控件及内部绘制实现
#include "fluenttabview.h"

#include <QApplication>
#include <QDynamicPropertyChangeEvent>
#include <QFontMetrics>
#include <QLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>
#include <QVariantAnimation>

namespace
{

/**
 * 构造四角半径独立的闭合轮廓, 用三次贝塞尔曲线近似四分之一圆弧
 * @param bounds 轮廓所在的矩形
 * @param topLeftRadius 左上角半径, 负值按 0 处理
 * @param topRightRadius 右上角半径, 负值按 0 处理
 * @param bottomLeftRadius 左下角半径, 负值按 0 处理
 * @param bottomRightRadius 右下角半径, 负值按 0 处理
 * @return 半径不超过矩形短边一半的闭合路径
 */
QPainterPath roundedCornerPath(
    const QRectF &bounds, qreal topLeftRadius, qreal topRightRadius, qreal bottomLeftRadius, qreal bottomRightRadius)
{
    topLeftRadius = qMax<qreal>(0, topLeftRadius); // 负半径按直角处理
    topRightRadius = qMax<qreal>(0, topRightRadius); // 右上角半径不得小于 0
    bottomLeftRadius = qMax<qreal>(0, bottomLeftRadius); // 左下角半径不得小于 0
    bottomRightRadius = qMax<qreal>(0, bottomRightRadius); // 右下角半径不得小于 0
    const qreal maximumRadius =
        qMax<qreal>(0, qMin(bounds.width(), bounds.height()) / 2.0); // 以短边的一半限制圆角, 空矩形使用直角
    topLeftRadius = qMin(topLeftRadius, maximumRadius); // 防止左上角圆弧越过矩形中心
    topRightRadius = qMin(topRightRadius, maximumRadius); // 防止右上角圆弧越过矩形中心
    bottomLeftRadius = qMin(bottomLeftRadius, maximumRadius); // 防止左下角圆弧越过矩形中心
    bottomRightRadius = qMin(bottomRightRadius, maximumRadius); // 防止右下角圆弧越过矩形中心
    // 1/4 圆弧的立方贝塞尔控制点比例(sqrt(2)-1 的 4/3 倍)
    constexpr qreal bezierControlRatio = 0.5522847498307936;

    QPainterPath path; // 按顺时针方向连接外框四条边及圆角
    path.moveTo(bounds.left() + topLeftRadius, bounds.top()); // 将左边平滑连接回顶边 // 从左上圆角与顶边的连接点开始
    path.lineTo(bounds.right() - topRightRadius, bounds.top()); // 沿顶边连接至右上圆角
    if (topRightRadius > 0) {
        path.cubicTo(bounds.right() - topRightRadius + bezierControlRatio * topRightRadius, bounds.top(),
            bounds.right(), bounds.top() + topRightRadius - bezierControlRatio * topRightRadius, bounds.right(),
            bounds.top() + topRightRadius); // 将顶边平滑连接到右边
    }
    path.lineTo(bounds.right(), bounds.bottom() - bottomRightRadius); // 沿右边连接至右下圆角
    if (bottomRightRadius > 0) {
        path.cubicTo(bounds.right(), bounds.bottom() - bottomRightRadius + bezierControlRatio * bottomRightRadius,
            bounds.right() - bottomRightRadius + bezierControlRatio * bottomRightRadius, bounds.bottom(),
            bounds.right() - bottomRightRadius, bounds.bottom()); // 将右边平滑连接到底边
    }
    path.lineTo(bounds.left() + bottomLeftRadius, bounds.bottom()); // 沿底边连接至左下圆角
    if (bottomLeftRadius > 0) {
        path.cubicTo(bounds.left() + bottomLeftRadius - bezierControlRatio * bottomLeftRadius, bounds.bottom(),
            bounds.left(), bounds.bottom() - bottomLeftRadius + bezierControlRatio * bottomLeftRadius, bounds.left(),
            bounds.bottom() - bottomLeftRadius); // 将底边平滑连接到左边
    }
    path.lineTo(bounds.left(), bounds.top() + topLeftRadius); // 沿左边连接至左上圆角
    if (topLeftRadius > 0) {
        path.cubicTo(bounds.left(), bounds.top() + topLeftRadius - bezierControlRatio * topLeftRadius,
            bounds.left() + topLeftRadius - bezierControlRatio * topLeftRadius, bounds.top(),
            bounds.left() + topLeftRadius, bounds.top()); // 将左边平滑连接回顶边
    }
    path.closeSubpath(); // 闭合外框, 供填充和描边共用
    return path; // 返回包含四角配置的完整轮廓
}

// 填充圆角背景, 不设置会裁掉外框的整数像素遮罩
void fillRoundedBackground(QPainter *painter, const QRectF &rectangle, const QColor &color, qreal topLeftRadius,
    qreal topRightRadius, qreal bottomLeftRadius, qreal bottomRightRadius)
{
    painter->setRenderHint(QPainter::Antialiasing, true); // 启用抗锯齿绘制
    painter->setPen(Qt::NoPen); // 背景区域只填充, 不重复绘制边线
    painter->setBrush(color); // 使用调用方传入的背景颜色
    painter->drawPath(roundedCornerPath(
        rectangle, topLeftRadius, topRightRadius, bottomLeftRadius, bottomRightRadius)); // 填充四角独立的背景轮廓
}

/**
 * 自绘圆角背景: 不依赖 QPalette / autoFillBackground, 避免宿主样式表,
 * QScrollArea viewport 等传播机制覆盖控件配色; 圆角直接用抗锯齿路径绘制,
 * 不设置 mask, 所以边角平滑且不会裁掉父控件的外边框
 */
class SolidBackedWidget : public QWidget
{
public:
    explicit SolidBackedWidget(QWidget *parent = nullptr) : QWidget(parent)
    {
    }

    // 标签栏仅使用顶部两个圆角, 底部直边与页面区域衔接
    qreal topLeftCornerRadius = 0; // 左上角背景半径
    qreal topRightCornerRadius = 0; // 右上角背景半径
    qreal bottomLeftCornerRadius = 0; // 左下角背景半径
    qreal bottomRightCornerRadius = 0; // 右下角背景半径

    // 由外层 FluentTabView::updateCorners 同步圆角参数; 每次修改后主动重绘
    void setCornerRadii(qreal topLeftRadius, qreal topRightRadius, qreal bottomLeftRadius, qreal bottomRightRadius)
    {
        topLeftCornerRadius = topLeftRadius; // 更新左上角背景弧度
        topRightCornerRadius = topRightRadius; // 更新右上角背景弧度
        bottomLeftCornerRadius = bottomLeftRadius; // 更新左下角背景弧度
        bottomRightCornerRadius = bottomRightRadius; // 更新右下角背景弧度
        update(); // 请求重绘当前控件
    }

protected:
    /**
     * 用属性 solidBackground 中保存的颜色绘制圆角背景,
     * 不依赖 QPalette, 避免被宿主样式表或 QScrollArea viewport 传播覆盖
     */
    void paintEvent(QPaintEvent *event) override
    {
        QWidget::paintEvent(event); // 保留 QWidget 的基础绘制处理
        const QColor backgroundColor = qvariant_cast<QColor>(property("solidBackground")); // 读取外层控件指定的背景色
        if (backgroundColor.isValid() == true) {
            QPainter painter(this); // 在当前控件上建立绘制上下文
            fillRoundedBackground(&painter, QRectF(rect()), backgroundColor, topLeftCornerRadius, topRightCornerRadius,
                bottomLeftCornerRadius, bottomRightCornerRadius); // 在当前控件范围内填充四角圆弧背景
        }
    }
};

// 绘制页面区域背景, 顶部直边与标签栏衔接
class SolidBackedStack final : public QStackedWidget
{
public:
    explicit SolidBackedStack(QWidget *parent = nullptr) : QStackedWidget(parent)
    {
    }

    // 四角半径: 左上, 右上, 左下, 右下
    qreal topLeftCornerRadius = 0; // 左上角背景半径
    qreal topRightCornerRadius = 0; // 右上角背景半径
    qreal bottomLeftCornerRadius = 0; // 左下角背景半径
    qreal bottomRightCornerRadius = 0; // 右下角背景半径

    // 由外层 FluentTabView::updateCorners 同步圆角参数; 每次修改后主动重绘
    void setCornerRadii(qreal topLeftRadius, qreal topRightRadius, qreal bottomLeftRadius, qreal bottomRightRadius)
    {
        topLeftCornerRadius = topLeftRadius; // 更新左上角背景弧度
        topRightCornerRadius = topRightRadius; // 更新右上角背景弧度
        bottomLeftCornerRadius = bottomLeftRadius; // 更新左下角背景弧度
        bottomRightCornerRadius = bottomRightRadius; // 更新右下角背景弧度
        update(); // 请求重绘当前控件
    }

protected:
    // 用属性 solidBackground 中保存的颜色绘制页面区域圆角背景
    void paintEvent(QPaintEvent *event) override
    {
        QStackedWidget::paintEvent(event); // 先完成页面栈自身的背景绘制
        const QColor backgroundColor = qvariant_cast<QColor>(property("solidBackground")); // 读取外层控件指定的背景色
        if (backgroundColor.isValid() == true) {
            QPainter painter(this); // 在当前控件上建立绘制上下文
            fillRoundedBackground(&painter, QRectF(rect()), backgroundColor, topLeftCornerRadius, topRightCornerRadius,
                bottomLeftCornerRadius, bottomRightCornerRadius); // 在当前控件范围内填充四角圆弧背景
        }
    }
};

/**
 * 标签条视口: 只负责裁剪横向溢出的标签, 自身不绘制任何背景
 * 如果让普通 QWidget 处理 paintEvent, 宿主样式表里的 background 规则
 * 会把它刷成白色, 盖住标签栏底色
 */
class TransparentViewport final : public QWidget
{
public:
    explicit TransparentViewport(QWidget *parent = nullptr) : QWidget(parent)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
    }
};

// 全部操作符号以几何中心绘制, 不使用字体字符, 避免不同字体的基线差异
class StripButton final : public QToolButton
{
public:
    // 操作按钮支持的几何符号
    enum Glyph {
        Add, // 新增标签的加号
        Back, // 向左滚动的箭头
        Forward // 向右滚动的箭头
    };
    StripButton(Glyph glyph, QWidget *parent) : QToolButton(parent), glyph(glyph)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this); // 在当前控件上建立绘制上下文
        painter.setRenderHint(QPainter::Antialiasing); // 启用抗锯齿绘制
        if (underMouse() == true && isEnabled() == true) {
            int backgroundAlpha = 22; // 悬停背景使用较浅透明度
            if (isDown() == true) {
                backgroundAlpha = 40; // 按下时加深按钮背景
            }
            painter.setBrush(QColor(70, 85, 90, backgroundAlpha)); // 区分按钮悬停和按下状态
            painter.setPen(Qt::NoPen); // 仅填充背景轮廓, 不额外描边
            painter.drawRoundedRect(QRectF(rect()).adjusted(3, 3, -3, -3), 4, 4); // 按钮四周留出 3 像素空隙
        }
        QColor color = symbolColor; // 符号颜色来自该按钮组的独立配置
        if (isEnabled() == false) {
            color.setAlpha(75); // 禁用按钮降低符号不透明度
        }
        painter.setPen(QPen(color, 1.0, Qt::SolidLine, Qt::RoundCap)); // 用圆头细线绘制加号
        const QPointF center(width() / 2.0, height() / 2.0); // 将按钮符号置于几何中心
        if (glyph == Add) {
            painter.drawLine(center + QPointF(-4, 0), center + QPointF(4, 0)); // 绘制加号的水平笔画
            painter.drawLine(center + QPointF(0, -4), center + QPointF(0, 4)); // 绘制加号的垂直笔画
        } else {
            qreal direction = 1; // 默认绘制朝右的滚动箭头
            if (glyph == Back) {
                direction = -1; // 左滚动按钮镜像箭头方向
            }
            QPainterPath triangle; // 用三角形轮廓表示滚动方向
            triangle.moveTo(center + QPointF(direction * 2, 0)); // 定位箭头尖端
            triangle.lineTo(center + QPointF(-direction * 2, -3)); // 连接箭头底边上端
            triangle.lineTo(center + QPointF(-direction * 2, 3)); // 连接箭头底边下端
            triangle.closeSubpath(); // 闭合三角箭头
            painter.fillPath(triangle, color); // 用按钮前景色填充滚动箭头
        }
    }

public:
    // 符号颜色由外层按按钮类别设置, 默认浅色文字
    QColor symbolColor = QColor(25, 26, 26);
private:
    Glyph glyph; // 此按钮需要绘制的操作符号
};

/**
 * 自绘标签背景, 文字, 图标, 关闭按钮和下划线滑条
 * 拖动时绘制同一套标签外观, 不使用 QTabBar 的原生拖动副本
 */
class FluentTabBar final : public QTabBar
{
public:
    /**
     * 初始化: 关闭原生基底与滚动按钮, 启用鼠标跟踪与键盘焦点,
     * 并建立下划线滑条的 320ms 位移动画(InOutCubic 缓动)
     */
    explicit FluentTabBar(QWidget *parent = nullptr) : QTabBar(parent)
    {
        setDrawBase(false); // 不绘制原生标签栏底线
        setElideMode(Qt::ElideRight); // 默认在标题末尾显示省略号
        setExpanding(false); // 标签宽度由外层布局分配
        setMouseTracking(true); // 未按鼠标时也更新标签悬停状态
        setUsesScrollButtons(false); // 滚动由外层两个箭头控制
        setFocusPolicy(Qt::StrongFocus); // 允许通过鼠标或 Tab 键获得焦点
        indicatorAnimation = new QVariantAnimation(this); // 让滑条动画随内部标签栏销毁
        indicatorAnimation->setDuration(320); // 滑条切换耗时 320 毫秒
        indicatorAnimation->setEasingCurve(QEasingCurve::InOutCubic); // 动画起止阶段缓慢, 中段加速
        connect(indicatorAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
            setIndicatorSpan(value.toRect()); // 将动画帧转换为实际滑条矩形
        });
    }

    // 接收动画帧中的滑条矩形
    void setIndicatorSpan(const QRect &rectangle)
    {
        indicatorSpanValue = rectangle; // 记录本帧需要绘制的滑条范围
        update(); // 请求重绘当前控件
    }

    // 初始化内部标签栏, 外层属性变化后由 updateAppearance 同步
    QColor selectedColor = QColor(240, 245, 249); // 选中标签底色 #F0F5F9
    QColor hoverColor = QColor(197, 212, 227); // 悬停标签底色 #C5D4E3
    QColor foregroundColor = QColor(25, 26, 26); // 标签文字颜色 #191A1A
    QColor closeSymbolColor = QColor(25, 26, 26); // 关闭符号颜色, 独立于标签文字
    QColor accentColor = QColor(0, 120, 212); // 下划线滑条强调色
    QColor tabBorderColor = QColor(70, 85, 90, 45); // 标签自身描边颜色
    int tabBorderWidth = 0; // 标签描边宽度, 0 表示不绘制
    int tabRadius = 8; // 标签顶部圆角半径
    int textLeftMargin = 12; // 文字左侧内边距
    int textRightMargin = 10; // 文字右侧内边距
    FluentTabViewFont::TextHorizontalAlignment horizontalAlignment =
        FluentTabViewFont::HorizontalLeft; // 文字在标签内的水平对齐方式
    FluentTabViewFont::TextVerticalAlignment verticalAlignment =
        FluentTabViewFont::VerticalCenter; // 文字在标签内的垂直对齐方式
    FluentTabViewFont::IconTextPosition iconPosition =
        FluentTabViewFont::IconBeforeText; // 图标与文字的相对位置
    bool closeButtonsVisible = false; // 是否绘制关闭按钮
    bool underlineMode = false; // 是否绘制底部下划线滑条
    QPixmap defaultPixmap; // 未显式设置图标时使用的默认图片
    int preferredHeight = 40; // 标签栏高度
    int minimumWidth = 100; // 单个标签最小宽度, 决定是否溢出
    int allocatedWidth = 240; // 布局后每个标签实际分配到的宽度
    int maximumWidth = 240; // 未溢出时单个标签最大宽度

    // 所有标签等宽, 宽度由外层 layoutStrip 计算后写入 allocatedWidth
    QSize tabSizeHint(int) const override
    {
        return QSize(allocatedWidth, preferredHeight); // 使用统一分配的标签尺寸
    }

    // 使标签矩形缓存失效, 并按新尺寸重绘
    void refreshGeometry()
    {
        // QTabBar 会缓存标签矩形, 字体变化会使缓存失效, 需主动刷新
        QEvent change(QEvent::FontChange); // 借用字体变化事件使 QTabBar 的尺寸缓存失效
        QTabBar::changeEvent(&change); // 要求基类重新计算标签矩形
        updateGeometry(); // 通知父布局重新查询标签栏尺寸
        if (underlineMode == true) {
            refreshIndicator(); // 标签尺寸变化后重新定位滑条
        }
        update(); // 请求重绘当前控件
    }

    // 下划线滑条: 跟随当前标签, 位于标签栏底部, 宽度贴合标签的文字范围
    int indicatorHeight() const
    {
        return 2; // 滑条固定为 2 像素高
    }

    // 计算指定标签标题下方的滑条范围, 无效索引返回空矩形
    QRect indicatorRectangleForIndex(int index) const
    {
        if (index < 0 || index >= count()) {
            return QRect(); // 无有效标签时不显示滑条
        }
        const QRect rectangle = tabRect(index).adjusted(0, 8, 0, 0); // 扣除标签顶部 8 像素留白
        // 与文字/content 的布局保持一致: 图标 + 可配置左右内边距
        QIcon icon = tabIcon(index); // 优先使用当前标签单独设置的图标
        if (icon.isNull() == true) {
            icon = QIcon(defaultPixmap); // 未设置标签图标时使用默认图片
        }
        int left = rectangle.left() + textLeftMargin; // 滑条左端与文字左边距对齐
        if (icon.isNull() == false) {
            left += iconSize().width() + 6; // 避开图标宽度及图文间隔
        }
        const int right = rectangle.right() - textRightMargin; // 滑条右端保留文字右边距
        const int indicatorThickness = indicatorHeight(); // 读取滑条的固定高度
        return QRect(left, rectangle.bottom() - indicatorThickness - 1, qMax(12, right - left),
            indicatorThickness); // 将滑条放在标签底部, 宽度至少 12 像素
    }

    // 直接定位滑条, 不播放动画(初始化, 几何变化, 切换风格时使用)
    void refreshIndicator()
    {
        indicatorAnimation->stop(); // 停止旧动画, 避免其后续帧覆盖新位置
        setIndicatorSpan(indicatorRectangleForIndex(currentIndex())); // 直接将滑条对齐当前标签
    }

    // 横向滑动 + 拉长: 起点 -> 拉长覆盖两标签 -> 终点
    void animateIndicator(int fromIndex, int toIndex)
    {
        const QRect target = indicatorRectangleForIndex(toIndex); // 计算新选中标签下方的滑条范围
        if (target.isEmpty() == true) {
            indicatorAnimation->stop(); // 停止旧动画, 避免其后续帧覆盖新位置
            setIndicatorSpan(QRect()); // 清除滑条, 避免保留上一帧残影
            return; // 没有目标标签, 无需启动动画
        }
        const QRect start = indicatorRectangleForIndex(fromIndex); // 计算上次选中标签下方的滑条范围
        if (start.isEmpty() == true || fromIndex == toIndex) {
            indicatorAnimation->stop(); // 停止旧动画, 避免其后续帧覆盖新位置
            setIndicatorSpan(target); // 无有效动画起点时直接定位到目标
            return; // 起点无效或目标未变时跳过动画
        }
        // 拉长阶段: 横跨起点与终点, 高度保持不变, 贴标签栏底部
        const int left = qMin(start.left(), target.left()); // 拉伸阶段覆盖两端中较左的位置
        const int right = qMax(start.right(), target.right()); // 拉伸阶段覆盖两端中较右的位置
        const int indicatorThickness = indicatorHeight(); // 读取滑条的固定高度
        const int top = qMin(start.top(), target.top()); // 保持拉伸滑条贴近标签底部
        QRect stretched(left, top, right - left, indicatorThickness); // 中间帧同时覆盖起点和目标标签

        indicatorAnimation->stop(); // 停止旧动画, 避免其后续帧覆盖新位置
        indicatorAnimation->setKeyValueAt(0.0, start); // 动画从旧标签下方开始
        indicatorAnimation->setKeyValueAt(0.5, stretched); // 动画中段伸展至同时覆盖两端
        indicatorAnimation->setKeyValueAt(1.0, target); // 动画结束时收缩到新标签下方
        indicatorAnimation->start(); // 开始播放本次标签切换动画
    }

protected:
    // 为每个标签提供相同的最小尺寸
    QSize minimumTabSizeHint(int) const override
    {
        return QSize(minimumWidth, preferredHeight); // 返回标签栏参与布局的最小尺寸
    }

    // 逐标签绘制: 背景/描边 -> 图标 -> 文字 -> 关闭按钮, 最后叠加下划线滑条
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this); // 在当前控件上建立绘制上下文
        painter.setRenderHint(QPainter::Antialiasing); // 启用抗锯齿绘制

        for (int index = 0; index < count(); ++index) {
            if (customDragging == true && index == dragIndex) {
                continue; // 拖动标签留到最后绘制, 避免重复显示
            }
            paintTab(painter, index, 0); // 普通标签在原有槽位绘制
        }
        // 被拖动的标签最后绘制, 压在其它标签之上
        if (customDragging == true && dragIndex >= 0 && dragIndex < count()) {
            paintTab(painter, dragIndex, dragOffset); // 最后绘制拖动标签, 避免被相邻标签覆盖
        }

        /**
         * 下划线滑条: 位于标签栏底部, 宽度贴合文字范围;
         * 拖动时若它属于被拖标签, 则同步跟随拖动位移
         */
        if (underlineMode == true && indicatorSpanValue.isEmpty() == false) {
            QRect span = indicatorSpanValue; // 从动画的当前帧取得滑条位置
            if (customDragging == true && dragIndex >= 0 && dragIndex < count()) {
                const QRect tab = tabRect(dragIndex).adjusted(0, 8, 0, 0); // 查询拖动标签在未平移时的位置
                if (span.left() >= tab.left() - 2 && span.right() <= tab.right() + 2) {
                    span.translate(dragOffset, 0); // 滑条属于拖动标签时同步水平位移
                }
            }
            painter.setPen(Qt::NoPen); // 仅填充背景轮廓, 不额外描边
            painter.setBrush(accentColor); // 滑条使用配置的强调色
            painter.drawRoundedRect(QRectF(span), 1, 1); // 以 1 像素圆角填充滑条两端
        }
    }

    // 更新悬停位置, 超过拖动阈值后按标签中心换位
    void mouseMoveEvent(QMouseEvent *event) override
    {
        const int previousHoverIndex = hoverIndex; // 记录鼠标移动前的标签悬停位置
        const int previousCloseHoverIndex = closeHoverIndex; // 记录鼠标移动前的关闭按钮悬停位置
        hoverIndex = tabAt(event->pos()); // 查找鼠标当前位置对应的标签
        closeHoverIndex = -1; // 先取消关闭按钮悬停, 命中后再赋值
        if (hoverIndex >= 0 && closeButtonRectangle(hoverIndex).contains(event->pos()) == true) {
            closeHoverIndex = hoverIndex; // 当前鼠标落在该标签的关闭按钮范围内
        }

        if (dragIndex >= 0 && isMovable() == true && event->buttons().testFlag(Qt::LeftButton) == true) {
            if (customDragging == false &&
                (event->pos() - dragPressPosition).manhattanLength() > QApplication::startDragDistance()) {
                customDragging = true; // 鼠标位移超过系统拖动阈值后开始排序
            }
            if (customDragging == true) {
                /**
                 * 鼠标按住标签中的位置(dragAnchor)始终跟随光标:
                 * 先按当前标签矩形算出位移, 再按越过的标签中心实时换位
                 */
                dragOffset =
                    event->pos().x() - dragAnchor - tabRect(dragIndex).left(); // 让按下时的标签内部位置持续贴合鼠标
                int target = dragIndex; // 未越过其他标签中心时保持原顺序
                const int pointerPosition = event->pos().x(); // 只使用鼠标横坐标判断换位
                for (int tabIndex = 0; tabIndex < count(); ++tabIndex) {
                    if (tabIndex == dragIndex) {
                        continue; // 换位只比较其他标签的中心
                    }
                    const int center = tabRect(tabIndex).center().x(); // 以相邻标签中心作为换位阈值
                    if (tabIndex > dragIndex && pointerPosition > center) {
                        target = qMax(target, tabIndex); // 向右拖动时记录跨过的最远标签
                    }
                    if (tabIndex < dragIndex && pointerPosition < center) {
                        target = qMin(target, tabIndex); // 向左拖动时记录跨过的最远标签
                    }
                }
                if (target != dragIndex) {
                    /**
                     * QTabBar::moveTab 会同步更新 pressedIndex / dragStartPosition,
                     * 并发出 tabMoved, FluentTabView 借此同步页面栈顺序
                     */
                    QTabBar::moveTab(dragIndex, target); // 交换标签位置并触发页面栈同步
                    dragIndex = target; // 后续拖动计算使用换位后的索引
                    dragOffset =
                        event->pos().x() - dragAnchor - tabRect(dragIndex).left(); // 让按下时的标签内部位置持续贴合鼠标
                }
                hoverIndex = -1; // 清除标签悬停高亮
                closeHoverIndex = -1; // 先取消关闭按钮悬停, 命中后再赋值
                update(); // 请求重绘当前控件
                event->accept(); // 此鼠标事件已由自绘交互处理
                /**
                 * 不交给 QTabBar::mouseMoveEvent, 否则它会启动内部 QMovableTabWidget,
                 * 用 QStyle 额外绘制一个跟随鼠标的标签副本
                 */
                return; // 自绘拖动完成后不启动基类的拖动副本
            }
        }

        if (previousHoverIndex != hoverIndex || previousCloseHoverIndex != closeHoverIndex) {
            update(); // 请求重绘当前控件
        }
        QTabBar::mouseMoveEvent(event); // 未进入自绘拖动时保留基类鼠标处理
    }

    // 鼠标移出标签栏时清除悬停高亮
    void leaveEvent(QEvent *event) override
    {
        hoverIndex = -1; // 清除标签悬停高亮
        closeHoverIndex = -1; // 先取消关闭按钮悬停, 命中后再赋值
        update(); // 请求重绘当前控件
        QTabBar::leaveEvent(event); // 交由基类完成鼠标离开处理
    }

    // 区分关闭按钮按下和标签拖动起点
    void mousePressEvent(QMouseEvent *event) override
    {
        pressedCloseIndex = -1; // 清除上一次关闭按钮按下记录
        customDragging = false; // 结束或复位自绘拖动状态
        dragIndex = -1; // 清除当前拖动标签
        dragOffset = 0; // 恢复标签的原始绘制位置
        const int index = tabAt(event->pos()); // 查找此次按下的标签
        // 按下关闭按钮时不进入拖动状态, 避免点击 X 时误触发布局变化
        if (event->button() == Qt::LeftButton && index >= 0 && isTabEnabled(index) == true &&
            closeButtonsVisible == true && closeButtonRectangle(index).contains(event->pos()) == true) {
            pressedCloseIndex = index; // 记录按下的关闭按钮, 松开时检查是否仍命中
            event->accept(); // 此鼠标事件已由自绘交互处理
            return; // 关闭按钮点击不参与标签选择和拖动
        }
        /**
         * 记录拖动起点和鼠标在标签内的相对位置(dragAnchor),
         * 之后用该锚点保证被拖标签始终贴合光标
         */
        if (event->button() == Qt::LeftButton && isMovable() == true && index >= 0 && isTabEnabled(index) == true) {
            dragIndex = index; // 记录准备拖动的标签
            dragPressPosition = event->pos(); // 使用标签栏局部坐标记录按下位置
            dragAnchor = event->pos().x() - tabRect(index).left(); // 保留鼠标相对标签左边缘的距离
        }
        QTabBar::mousePressEvent(event); // 交由基类更新标签选择和按下状态
    }

    // 确认关闭点击或结束拖动, 清除按下状态
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (pressedCloseIndex >= 0) {
            const int index = pressedCloseIndex; // 保留待检查的关闭标签索引
            pressedCloseIndex = -1; // 清除上一次关闭按钮按下记录
            if (event->button() == Qt::LeftButton && closeButtonsVisible == true && index < count() &&
                isTabEnabled(index) == true && closeButtonRectangle(index).contains(event->pos()) == true) {
                emit tabCloseRequested(index); // 将关闭请求交给外层页面管理逻辑
            }
            event->accept(); // 此鼠标事件已由自绘交互处理
            update(); // 请求重绘当前控件
            return; // 关闭点击处理完毕, 不再转发给标签栏
        }
        // 基类结束按下状态; 它的 pressedIndex 已随 moveTab 更新到最终位置
        customDragging = false; // 结束或复位自绘拖动状态
        dragIndex = -1; // 清除当前拖动标签
        dragOffset = 0; // 恢复标签的原始绘制位置
        QTabBar::mouseReleaseEvent(event); // 释放基类保存的标签按下状态
        // 拖动覆盖层可能画在别的标签上方, 松开时整栏刷新以清除残影
        update(); // 请求重绘当前控件
    }

private:
    /**
     * 绘制一个标签的背景, 图标, 标题和关闭按钮
     * @param painter 当前标签栏的画笔
     * @param index 待绘制的标签索引
     * @param horizontalOffset 拖动时相对标签原位置的水平偏移
     */
    void paintTab(QPainter &painter, int index, int horizontalOffset) const
    {
        QRectF rectangle = tabRect(index).adjusted(0, 8, 0, 0); // 为标签顶部保留 8 像素空隙
        rectangle.translate(horizontalOffset, 0); // 被拖动的标签随鼠标水平移动
        const bool dragged = customDragging == true && index == dragIndex; // 识别当前需要绘制拖动副本的标签
        const bool selected = index == currentIndex() || dragged == true; // 拖动标签保留选中背景
        const bool hovered = index == hoverIndex && dragged == false; // 拖动标签不叠加悬停外观

        // 标签背景始终绘制, underline 模式只额外叠加底部滑条, 不改变标签配色
        {
            const qreal radius = qMin<qreal>(qMax(0, tabRadius),
                qMin(rectangle.width(), rectangle.height()) / 2.0); // 标签圆角不得超过自身短边的一半
            const qreal foot = qMin<qreal>(4, radius); // 底部外扩弧的宽度最多为 4 像素
            QPainterPath shape; // 保存选中或悬停标签的背景轮廓
            if (selected == true) {
                // 顶部圆角与底部内凹的"脚"让标签和内容区自然衔接
                const qreal leftEdge = rectangle.left(), rightEdge = rectangle.right(); // 读取标签左右边界供轮廓计算
                const qreal topEdge = rectangle.top(),
                            bottomEdge = rectangle.bottom(); // 读取标签上下边界供轮廓计算
                shape.moveTo(leftEdge, bottomEdge); // 从标签左下角开始绘制
                shape.quadTo(leftEdge + foot, bottomEdge, leftEdge + foot,
                    bottomEdge - foot); // 绘制与页面衔接的左下内凹弧
                shape.lineTo(leftEdge + foot, topEdge + radius); // 沿左侧直边连接上方圆角
                shape.quadTo(leftEdge + foot, topEdge, leftEdge + foot + radius,
                    topEdge); // 绘制标签左上圆角
                shape.lineTo(rightEdge - foot - radius, topEdge); // 沿顶边连接右上圆角
                shape.quadTo(rightEdge - foot, topEdge, rightEdge - foot,
                    topEdge + radius); // 绘制标签右上圆角
                shape.lineTo(rightEdge - foot, bottomEdge - foot); // 沿右侧直边连接下方外扩弧
                shape.quadTo(rightEdge - foot, bottomEdge, rightEdge, bottomEdge); // 绘制与页面衔接的右下内凹弧
                shape.closeSubpath(); // 沿底边闭合标签背景
                painter.fillPath(shape, selectedColor); // 填充选中标签的背景
            } else if (hovered == true) {
                shape.addRoundedRect(rectangle.adjusted(4, 0, -4, -3), qMax<qreal>(2, radius - 2),
                    qMax<qreal>(2, radius - 2)); // 悬停背景与相邻标签留出间隔
                painter.fillPath(shape, hoverColor); // 填充未选中标签的悬停背景
            }
            // 标签描边(与最外层边框相互独立), 默认 tabBorderWidth=0 不画
            if (tabBorderWidth > 0 && (selected == true || hovered == true) && shape.isEmpty() == false) {
                painter.strokePath(shape, QPen(tabBorderColor, tabBorderWidth)); // 按独立配置描绘标签轮廓
            }
            if (selected == false && hovered == false && index + 1 < count() && index + 1 != currentIndex() &&
                index + 1 != hoverIndex) {
                painter.setPen(QColor(70, 85, 90, 45)); // 相邻普通标签之间使用浅色分隔线
                painter.drawLine(QPointF(rectangle.right(), rectangle.top() + 8),
                    QPointF(rectangle.right(), rectangle.bottom() - 8)); // 在普通标签右侧绘制上下各缩进 8 像素的分隔线
            }
        }

        // 内容区 = 标签矩形扣掉左右文字边距, 关闭按钮可见时再让出右侧空间
        QRect contentRectangle =
            rectangle.toAlignedRect().adjusted(textLeftMargin, 0, -textRightMargin, 0); // 从标签范围中扣除左右内容边距
        if (closeButtonsVisible == true) {
            contentRectangle.setRight(
                closeButtonRectangle(index).left() - 3 + horizontalOffset); // 在关闭按钮前预留 3 像素空隙
        }

        // 图标与文字按配置的位置关系各自占据一块区域, 互不重叠
        QRect textRectangle = contentRectangle; // 文字区域先取整个内容区
        QIcon icon = tabIcon(index); // 优先使用当前标签单独设置的图标
        if (icon.isNull() == true) {
            icon = QIcon(defaultPixmap); // 未设置标签图标时使用默认图片
        }
        if (icon.isNull() == false) {
            const QSize iconDimensions = iconSize(); // 读取配置的标签图标尺寸
            const int iconWidth = qMin(iconDimensions.width(), contentRectangle.width()); // 图标宽度不超过内容区
            const int iconHeight = qMin(iconDimensions.height(), contentRectangle.height()); // 图标高度不超过内容区
            QRect iconRectangle; // 记录最终图标绘制位置
            switch (iconPosition) {
            case FluentTabViewFont::IconBeforeText:
                // 图标在文字左侧, 文字区域从图标右边开始
                iconRectangle = QRect(contentRectangle.left(),
                    contentRectangle.center().y() - iconHeight / 2, iconWidth, iconHeight);
                textRectangle.setLeft(iconRectangle.right() + 6); // 图标与文字间隔 6 像素
                break;
            case FluentTabViewFont::IconAfterText:
                // 图标在文字右侧, 文字区域在图标左边结束
                iconRectangle = QRect(contentRectangle.right() - iconWidth,
                    contentRectangle.center().y() - iconHeight / 2, iconWidth, iconHeight);
                textRectangle.setRight(iconRectangle.left() - 6); // 图标与文字间隔 6 像素
                break;
            case FluentTabViewFont::IconAboveText:
                // 图标在文字上方, 文字区域从图标下方开始
                iconRectangle = QRect(contentRectangle.center().x() - iconWidth / 2,
                    contentRectangle.top(), iconWidth, iconHeight);
                textRectangle.setTop(iconRectangle.bottom() + 2); // 图标与文字间隔 2 像素
                break;
            case FluentTabViewFont::IconBelowText:
                // 图标在文字下方, 文字区域在图标上方结束
                iconRectangle = QRect(contentRectangle.center().x() - iconWidth / 2,
                    contentRectangle.bottom() - iconHeight, iconWidth, iconHeight);
                textRectangle.setBottom(iconRectangle.top() - 2); // 图标与文字间隔 2 像素
                break;
            }
            iconRectangle.translate(horizontalOffset, 0); // 拖动标签时图标跟随水平位移
            QIcon::Mode iconMode = QIcon::Disabled; // 默认按禁用状态绘制图标
            if (isTabEnabled(index) == true) {
                iconMode = QIcon::Normal; // 可用标签显示正常图标
            }
            icon.paint(&painter, iconRectangle, Qt::AlignCenter, iconMode); // 按照标签可用状态绘制图标
        }

        // 水平对齐决定文字靠左, 居中或靠右, 垂直对齐决定文字靠上, 居中或靠下
        Qt::Alignment textFlags = Qt::Alignment(); // 最终传给 drawText 的对齐标志, 初始为空标志集
        switch (horizontalAlignment) {
        case FluentTabViewFont::HorizontalLeft:
            textFlags |= Qt::AlignLeft; // 文字靠左
            break;
        case FluentTabViewFont::HorizontalCenter:
            textFlags |= Qt::AlignHCenter; // 文字水平居中
            break;
        case FluentTabViewFont::HorizontalRight:
            textFlags |= Qt::AlignRight; // 文字靠右
            break;
        }
        switch (verticalAlignment) {
        case FluentTabViewFont::VerticalTop:
            textFlags |= Qt::AlignTop; // 文字靠上
            break;
        case FluentTabViewFont::VerticalCenter:
            textFlags |= Qt::AlignVCenter; // 文字垂直居中
            break;
        case FluentTabViewFont::VerticalBottom:
            textFlags |= Qt::AlignBottom; // 文字靠下
            break;
        }

        // 文字颜色由 tabTextColor 决定;underline 模式不改变标签文字颜色
        QColor renderedTextColor = foregroundColor; // 使用正常标题颜色, 禁用时仅降低不透明度
        if (isTabEnabled(index) == false) {
            renderedTextColor.setAlpha(105); // 禁用标签的文字采用较低不透明度
        }
        painter.setPen(renderedTextColor); // 应用当前标签对应的文字颜色
        const QString text = fontMetrics().elidedText(
            tabText(index), elideMode(), qMax(0, textRectangle.width())); // 按实际剩余宽度省略过长标题
        painter.drawText(textRectangle, textFlags, text); // 按配置的水平与垂直对齐方式绘制标题

        if (closeButtonsVisible == true) {
            drawCloseButton(&painter, index, horizontalOffset); // 关闭按钮与拖动标签保持相同位移
        }
    }

    // 关闭按钮固定 22x22, 位于标签右侧 6px 处, 垂直居中于标签行
    QRect closeButtonRectangle(int index) const
    {
        const QRect rectangle = tabRect(index).adjusted(0, 8, 0, 0); // 扣除标签顶部 8 像素留白
        return QRect(rectangle.right() - 28, (preferredHeight + 8) / 2 - 11, 22,
            22); // 关闭按钮为 22 像素方形, 距标签右边缘 6 像素
    }

    // 绘制关闭按钮: 悬停时带浅色圆角底;horizontalOffset 用于拖动中的跟随绘制
    void drawCloseButton(QPainter *painter, int index, int horizontalOffset = 0) const
    {
        const QRect rectangle =
            closeButtonRectangle(index).translated(horizontalOffset, 0); // 关闭按钮随所属标签一起移动
        if (closeHoverIndex == index && horizontalOffset == 0) {
            painter->setPen(Qt::NoPen); // 背景区域只填充, 不重复绘制边线
            painter->setBrush(QColor(70, 78, 86, 28)); // 关闭按钮悬停时增加浅色底
            painter->drawRoundedRect(rectangle, 4, 4); // 关闭按钮悬停底使用 4 像素圆角
        }

        QColor renderedCloseColor = closeSymbolColor; // 关闭符号使用独立配置的颜色
        if (isTabEnabled(index) == false) {
            renderedCloseColor.setAlpha(105); // 禁用标签的关闭符号同步降低不透明度
        }
        painter->setPen(QPen(renderedCloseColor, 1.25, Qt::SolidLine, Qt::RoundCap)); // 关闭符号使用圆头线段
        const QPointF center = QRectF(rectangle).center(); // 让关闭符号在按钮区域内居中
        painter->drawLine(center + QPoint(-4, -4), center + QPoint(4, 4)); // 绘制关闭符号左上至右下的斜线
        painter->drawLine(center + QPoint(4, -4), center + QPoint(-4, 4)); // 绘制关闭符号右上至左下的斜线
    }

    int hoverIndex = -1; // 当前鼠标悬停的标签索引, -1 表示无
    int closeHoverIndex = -1; // 当前鼠标悬停的关闭按钮所属标签索引
    int pressedCloseIndex = -1; // 当前被按下的关闭按钮所属标签索引
    // 拖动位置均使用标签栏局部坐标
    bool customDragging = false; // 是否已超过拖动阈值并进入自绘排序
    int dragIndex = -1; // 正在拖动的标签索引, -1 表示未拖动
    int dragOffset = 0; // 拖动标签相对原槽位的水平偏移
    int dragAnchor = 0; // 鼠标按下位置相对标签左边缘的距离
    QPoint dragPressPosition; // 开始按下时的标签栏局部坐标
    QRect indicatorSpanValue; // 当前动画帧的滑条矩形
    QVariantAnimation *indicatorAnimation = nullptr; // 由标签栏持有的滑条矩形动画
};

} // 文件内部实现

// 构造: 搭建标签栏, 滚动按钮与页面栈, 并连接各控件之间的联动信号
FluentTabView::FluentTabView(QWidget *parent)
    : FluentTabViewFont(parent), tabBarContainer(new SolidBackedWidget(this)),
      tabBarViewport(new TransparentViewport(tabBarContainer)), tabBarWidget(new FluentTabBar(tabBarViewport)),
      backButton(new StripButton(StripButton::Back, tabBarContainer)),
      forwardButton(new StripButton(StripButton::Forward, tabBarContainer)),
      addButton(new StripButton(StripButton::Add, tabBarContainer)), pageStack(new SolidBackedStack(this))
{
    initializeLayout(); // 创建布局并配置内部按钮
    setTabsClosable(true); // 默认显示标签关闭按钮
    setTabsMovable(true); // 默认允许拖动标签排序
    setAutoAddRemovePages(true); // 默认点击加号或关闭按钮时自动增删页面
    setAddButtonVisible(true); // 默认显示新增标签按钮
    connectInteractions(); // 连接页面和标签的双向联动
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
}

// 子页面随后由 QWidget 析构, 先断开所有引用本类成员的连接
FluentTabView::~FluentTabView()
{
    disconnect(tabBarWidget, nullptr, this, nullptr); // 停止标签同步回调
    disconnect(pageStack, nullptr, this, nullptr); // 停止页面同步回调
    for (QWidget *page : originalPageMarkers.keys()) {
        page->removeEventFilter(this); // 不再接收页面销毁阶段的属性事件
        disconnect(page, &QWidget::windowTitleChanged, this, nullptr); // 停止标题同步, 避免析构阶段访问标签栏
        disconnect(page, &QObject::destroyed, this, nullptr); // 解除页面销毁监听, 避免移除后继续修改标签
    }
}

// 初始化标签视口和页面区域
void FluentTabView::initializeLayout()
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding); // 标签视图随父布局扩展

    auto *rootLayout = new QVBoxLayout(this); // 标签栏和页面区按上下顺序排列
    rootLayout->setContentsMargins(0, 0, 0, 0); // 初始不留边距, 外框宽度稍后由外观更新设置
    rootLayout->setSpacing(0); // 标签栏和页面区之间不留缝隙

    /**
     * 视口只负责裁剪; 左右按钮固定在两端, 不遮盖标签的点击区域
     * 显式把内部控件背景设为透明, 优先级高于宿主的 background 规则,
     * 防止宿主样式表把标签栏底色刷成白色
     */
    tabBarViewport->setStyleSheet(QStringLiteral("background: transparent;")); // 视口透出标签栏容器背景
    tabBarWidget->setStyleSheet(QStringLiteral("background: transparent;")); // 标签之间的空隙透出容器背景
    tabBarContainer->installEventFilter(this); // 容器宽度改变时重新计算标签布局
    tabBarViewport->setObjectName(QStringLiteral("tabViewport")); // 保留标签视口的查找名称
    backButton->setObjectName(QStringLiteral("scrollBackButton")); // 标识左滚动按钮
    forwardButton->setObjectName(QStringLiteral("scrollForwardButton")); // 标识右滚动按钮
    addButton->setObjectName(QStringLiteral("addTabButton")); // 标识新增标签按钮
    backButton->setAccessibleName(tr("Scroll tabs left")); // 向屏幕阅读器说明左滚动操作
    forwardButton->setAccessibleName(tr("Scroll tabs right")); // 向屏幕阅读器说明右滚动操作
    addButton->setAccessibleName(tr("New tab")); // 向屏幕阅读器说明新增操作
    for (auto *button : {backButton, forwardButton, addButton}) {
        button->setAutoRaise(true); // 使用轻量按钮外观
        button->setFocusPolicy(Qt::StrongFocus); // 允许鼠标和 Tab 键将焦点交给按钮
    }
    backButton->setAutoRepeat(true); // 允许长按连续滚动
    forwardButton->setAutoRepeat(true); // 允许长按连续滚动
    backButton->hide(); // 初始没有溢出, 不显示左滚动按钮
    forwardButton->hide(); // 初始没有溢出, 不显示右滚动按钮
    addButton->hide(); // 新增按钮默认隐藏, 由公开属性控制显示
    connect(backButton, &QToolButton::clicked, this, [this] {
        scrollStrip(-1); // 左箭头将视口向前移动一个标签
    });
    connect(forwardButton, &QToolButton::clicked, this, [this] {
        scrollStrip(1); // 右箭头将视口向后移动一个标签
    });

    rootLayout->addWidget(tabBarContainer); // 标签栏放在页面区上方
    rootLayout->addWidget(pageStack, 1); // 页面栈占用标签栏以外的剩余高度
}

// 统一建立用户交互与页面同步的信号连接
void FluentTabView::connectInteractions()
{
    connect(tabBarWidget, &QTabBar::currentChanged, this, [this](int index) {
        layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
        // 按更新后的标签位置计算上次选中项和当前项之间的动画
        if (underlineIndicatorValue == true && lastIndicatorIndex >= 0) {
            auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
            customTabBar->animateIndicator(lastIndicatorIndex, index); // 播放上次选中项到当前项的滑条动画
        } else if (underlineIndicatorValue == true) {
            static_cast<FluentTabBar *>(tabBarWidget)->refreshIndicator(); // 没有动画起点时直接对齐当前标签
        }
        lastIndicatorIndex = index; // 记录本次选择, 供下次切换动画使用
        if (pageStack->currentIndex() != index) {
            pageStack->setCurrentIndex(index); // 同步当前选中位置
        }
    });
    connect(tabBarWidget, &QTabBar::tabCloseRequested, this, [this](int index) {
        QPointer<QWidget> page = widget(index); // 外部关闭回调可能立即销毁页面
        emit tabCloseRequested(index); // 将关闭请求交给外层页面管理逻辑
        // 自动删除模式下, 仅删除关闭回调执行后仍在容器中的页面
        if (autoAddRemovePagesValue == true && page.isNull() == false && indexOf(page) >= 0) {
            removeTab(indexOf(page), true); // 使用回调执行后的索引删除原页面
        }
    });
    connect(tabBarWidget, &QTabBar::tabMoved, this, [this](int from, int to) {
        QWidget *page = pageStack->widget(from); // 找到拖动前索引对应的页面
        if (page != nullptr) {
            const QSignalBlocker blocker(pageStack); // 换位过程中不向外暴露临时选择
            pageStack->removeWidget(page); // 先从旧位置取出页面, 不销毁页面对象
            pageStack->insertWidget(to, page); // 将页面插入与标签一致的新位置
            pageStack->setCurrentIndex(tabBarWidget->currentIndex()); // 页面选择跟随标签栏最终索引
        }
        emit tabMoved(from, to); // 页面顺序同步后再通知外部
    });
    connect(pageStack, &QStackedWidget::currentChanged, this, [this](int index) {
        if (tabBarWidget->currentIndex() != index) {
            tabBarWidget->setCurrentIndex(index); // 将页面选择同步到对应标签
        }
        emit currentChanged(index); // 标签和页面选择一致后通知外部
    });
    connect(this, &FluentTabViewBorder::cornerRadiiChanged, this,
        &FluentTabView::updateCorners); // 独立圆角修改后刷新容器背景
    connect(addButton, &QToolButton::clicked, this, [this]() {
        emit addTabRequested(); // 先允许调用方响应新增请求
        // 自动新增模式下创建空白页面并选中
        if (autoAddRemovePagesValue == true) {
            auto *page = new QWidget(this); // 自动新增模式下创建空白页面
            const int index = addTab(page, tr("Tab %1").arg(count() + 1)); // 按当前页数为新页面生成标题
            setCurrentIndex(index); // 选中新插入的页面
        }
    });
}

// 标签增删接口: 对外提供追加, 插入, 移除与清空操作, 内部统一转发给 insertTab/takeTab
int FluentTabView::addTab(QWidget *page, const QString &text)
{
    return insertTab(count(), page, QIcon(), text); // 在末尾插入不带独立图标的标签页
}

int FluentTabView::addTab(QWidget *page, const QIcon &icon, const QString &text)
{
    return insertTab(count(), page, icon, text); // 在末尾插入带图标的标签页
}

void FluentTabView::addPage(QWidget *page)
{
    if (page == nullptr) {
        return; // 空页面不参与标题计算
    }
    QString title = page->windowTitle(); // 优先使用页面标题
    if (title.isEmpty() == true) {
        title = tr("Tab %1").arg(count() + 1); // 无标题时生成默认名称
    }
    addTab(page, title); // 按页面标题追加标签
}

void FluentTabView::insertPage(int index, QWidget *page)
{
    if (page == nullptr) {
        return; // 空页面不参与标题计算
    }
    QString title = page->windowTitle(); // 优先使用页面标题
    if (title.isEmpty() == true) {
        title = tr("Tab %1").arg(index + 1); // 无标题时生成默认名称
    }
    insertTab(index, page, title); // 按页面标题插入标签
}

void FluentTabView::removePage(int index)
{
    takeTab(index); // Designer 撤销系统保留页面所有权, 此接口不销毁页面
}

int FluentTabView::insertTab(int index, QWidget *page, const QString &text)
{
    return insertTab(index, page, QIcon(), text); // 复用带图标的插入实现, 空图标允许默认图标回退
}

int FluentTabView::insertTab(int index, QWidget *page, const QIcon &icon, const QString &text)
{
    if (page == nullptr || page == this || page->isAncestorOf(this) == true) {
        return -1; // 拒绝空页面以及形成父子循环的页面
    }
    if (page == tabBarContainer || page == tabBarViewport || page == tabBarWidget || page == pageStack ||
        page == backButton || page == forwardButton || page == addButton) {
        return -1; // 内部组成控件不能作为页面插入
    }
    const int existingIndex = indexOf(page); // 同一页面只能对应一个标签
    if (existingIndex >= 0) {
        return existingIndex; // 已有页面直接返回原索引, 不重复创建标签
    }
    const int previousIndex = currentIndex(); // 用于判断操作是否改变当前索引
    QWidget *previousPage = currentWidget(); // 保留原选中页面, 避免索引移动后切换到其他页
    index = qBound(0, index, count()); // 规范插入位置
    originalPageMarkers.insert(
        page, page->property("fluentTabViewPage")); // 备份调用方原先的背景标记, 包括属性不存在的状态
    page->setProperty("fluentTabViewPage", true); // 接管页面背景标记
    {
        const QSignalBlocker tabBlocker(tabBarWidget); // 标签结构更新完成前不转发选择变化
        const QSignalBlocker pageBlocker(pageStack); // 页面栈更新完成前不转发选择变化
        pageStack->insertWidget(index, page); // 先将页面纳入页面栈的所有权
        tabBarWidget->insertTab(index, icon, text); // 在相同位置插入标题和图标
        if (previousPage != nullptr) {
            pageStack->setCurrentWidget(previousPage); // 插入不改变原先可见的页面
        }
        tabBarWidget->setCurrentIndex(pageStack->currentIndex()); // 在解除信号屏蔽前对齐两个容器的选择
    }
    page->installEventFilter(this); // 跟踪页面图标动态属性
    connect(page, &QWidget::windowTitleChanged, this, [this, page](const QString &title) {
        const int changedIndex = indexOf(page); // 标题变化时页面可能已被移除
        if (changedIndex < 0) {
            return; // 页面不属于此容器时忽略
        }
        if (tabBarWidget->tabText(changedIndex) == title) {
            return; // 文字相同时不重复更新
        }
        tabBarWidget->setTabText(changedIndex, title); // 把页面标题同步到标签
        layoutStrip(true); // 标题变化后重新计算省略与滚动
        if (changedIndex == currentIndex()) {
            emit pageTitleChanged(title); // 当前页改名时通知 Designer 刷新属性表
        }
    });
    connect(page, &QObject::destroyed, this, [this, page] {
        const int removedIndex = pageStack->indexOf(page); // destroyed 在页面栈移除前发送
        originalPageMarkers.remove(page); // 销毁页面后不再保留其背景备份
        if (removedIndex >= 0) {
            const QSignalBlocker tabBlocker(tabBarWidget); // 标签结构更新完成前不转发选择变化
            tabBarWidget->removeTab(removedIndex); // 外部销毁页面时同步删除标签
        }
    });
    if (icon.isNull() == true) {
        updatePageIcon(page); // 读取该页面动态属性中的图标
    }
    lastIndicatorIndex = currentIndex(); // 结构变化后重设下一次滑条动画的起始索引
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (previousIndex != currentIndex()) {
        emit currentChanged(currentIndex()); // 观察者此时看到一致的标签和页面
    }
    return index; // 返回新标签和页面共同使用的索引
}

// 以下为标签页基础读取接口, 直接转发给内部标签栏或页面栈
QWidget *FluentTabView::widget(int index) const
{
    return pageStack->widget(index); // 索引无效时由页面栈返回空指针
}
int FluentTabView::indexOf(const QWidget *page) const
{
    return pageStack->indexOf(page); // 页面不属于此容器时返回 -1
}
int FluentTabView::count() const
{
    return tabBarWidget->count(); // 标签数量与页面栈数量保持一致
}
int FluentTabView::currentIndex() const
{
    return tabBarWidget->currentIndex(); // 没有页面时返回 -1
}
QWidget *FluentTabView::currentWidget() const
{
    return pageStack->currentWidget(); // 返回当前显示的页面, 空容器返回空指针
}
QString FluentTabView::tabText(int index) const
{
    return tabBarWidget->tabText(index); // 读取指定标签的标题
}
void FluentTabView::setTabText(int index, const QString &text)
{
    QWidget *page = widget(index); // 找到标签对应的页面
    if (page == nullptr) {
        return; // 索引无效时不更新任何内容
    }
    const QSignalBlocker titleBlocker(page); // 回写标题期间屏蔽同名信号, 避免循环调用
    page->setWindowTitle(text); // 页面标题是 Designer 持久化的名称来源
    tabBarWidget->setTabText(index, text); // 更新标签文字, 页面对象不变
    layoutStrip(true); // 标题变化后重新计算省略与滚动
    if (index == currentIndex()) {
        emit pageTitleChanged(text); // 当前页改名时通知 Designer 刷新属性表
    }
}

QString FluentTabView::pageTitle() const
{
    const int index = currentIndex(); // 以当前选中页为编辑目标
    if (index < 0) {
        return QString(); // 没有页面时返回空标题
    }
    return tabText(index); // 返回当前页标签文字
}

void FluentTabView::setPageTitle(const QString &title)
{
    const int index = currentIndex(); // 以当前选中页为编辑目标
    if (index < 0) {
        return; // 没有页面时忽略设置
    }
    setTabText(index, title); // 统一走标签文字接口, 同时回写页面标题
}
QIcon FluentTabView::tabIcon(int index) const
{
    return tabBarWidget->tabIcon(index); // 读取指定标签的独立图标
}
void FluentTabView::setTabIcon(int index, const QIcon &icon)
{
    tabBarWidget->setTabIcon(index, icon); // 替换指定标签的独立图标
}
bool FluentTabView::isTabEnabled(int index) const
{
    return tabBarWidget->isTabEnabled(index); // 查询指定标签能否被用户选择
}
void FluentTabView::setTabEnabled(int index, bool enabled)
{
    tabBarWidget->setTabEnabled(index, enabled); // 控制指定标签的交互可用状态
}

// 解除标签与页面的关联, 页面父对象不变
QWidget *FluentTabView::takeTab(int index)
{
    QWidget *page = pageStack->widget(index); // 查找需要移除的页面
    if (page == nullptr) {
        return nullptr; // 无效索引不改变容器内容
    }
    const int previousIndex = currentIndex(); // 用于判断操作是否改变当前索引
    QWidget *previousPage = currentWidget(); // 保留原选中页面, 避免索引移动后切换到其他页
    page->removeEventFilter(this); // 停止管理已取出的页面
    disconnect(page, &QWidget::windowTitleChanged, this, nullptr); // 停止标题同步, 取出的页面改名不再影响标签
    disconnect(page, &QObject::destroyed, this, nullptr); // 解除页面销毁监听, 避免移除后继续修改标签
    {
        const QSignalBlocker tabBlocker(tabBarWidget); // 标签结构更新完成前不转发选择变化
        const QSignalBlocker pageBlocker(pageStack); // 页面栈更新完成前不转发选择变化
        tabBarWidget->removeTab(index); // 移除页面对应的标签
        pageStack->removeWidget(page); // 先从旧位置取出页面, 不销毁页面对象
        pageStack->setCurrentIndex(tabBarWidget->currentIndex()); // 页面选择跟随标签栏最终索引
    }
    page->hide(); // removeWidget 不解除父对象, 保持 Designer 的所有权语义
    page->setProperty(
        "fluentTabViewPage", originalPageMarkers.take(page)); // 恢复接管前的标记, 原属性不存在时删除该属性
    lastIndicatorIndex = currentIndex(); // 结构变化后重设下一次滑条动画的起始索引
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (previousIndex != currentIndex() || previousPage != currentWidget()) {
        emit currentChanged(currentIndex()); // 页面或索引改变时通知使用方
    }
    return page; // 返回仍然存活且父对象未改变的页面
}

void FluentTabView::removeTab(int index, bool deletePage)
{
    QWidget *page = takeTab(index); // 先解除页面和标签的关联
    if (deletePage == true && page != nullptr) {
        page->deleteLater(); // 延迟销毁页面, 允许当前事件处理完成
    }
}

void FluentTabView::clear(bool deletePages)
{
    while (count() > 0) {
        removeTab(count() - 1, deletePages); // 从末尾清理, 避免剩余页面反复移动索引
    }
}

void FluentTabView::moveTab(int from, int to)
{
    if (from < 0 || from >= count() || to < 0 || to >= count() || from == to) {
        return; // 索引相同或越界时不调整顺序
    }
    tabBarWidget->moveTab(from, to); // 移动标签, tabMoved 连接会同步页面栈顺序
    lastIndicatorIndex = currentIndex(); // 重设下一次滑条动画的起始索引
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
}

// 标签交互开关: 关闭按钮与拖动能力的读取和设置
bool FluentTabView::tabsClosable() const
{
    return static_cast<FluentTabBar *>(tabBarWidget)->closeButtonsVisible; // 返回自绘关闭按钮的开关
}

void FluentTabView::setTabsClosable(bool closable)
{
    const auto previousValue = tabsClosable(); // 记录原关闭按钮显示状态, 用于判断是否需要通知
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->closeButtonsVisible = closable; // 内部标签栏按此开关绘制关闭按钮
    customTabBar->refreshGeometry(); // 更新标签矩形和滑条位置
    if (tabsClosable() != previousValue) {
        emit tabsClosableChanged(tabsClosable()); // 通知关闭按钮显示状态已改变
    }
}
bool FluentTabView::tabsMovable() const
{
    return tabBarWidget->isMovable(); // 返回标签栏记录的拖动开关
}
void FluentTabView::setTabsMovable(bool movable)
{
    const auto previousValue = tabsMovable(); // 记录原标签可拖动状态, 用于判断是否需要通知
    tabBarWidget->setMovable(movable); // 让基类记录标签拖动开关
    if (tabsMovable() != previousValue) {
        emit tabsMovableChanged(tabsMovable()); // 通知标签可拖动状态已改变
    }
}

// 边框与标签描边属性: 修改后刷新外观, 布局和背景圆角
QColor FluentTabView::borderColor() const
{
    return borderColorValue; // 返回当前外边框颜色
}
void FluentTabView::setBorderColor(const QColor &color)
{
    if (borderColorValue == color) {
        return; // 属性未变时不重复重绘和通知
    }
    borderColorValue = color; // 更新外边框颜色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    emit borderColorChanged(color); // 通知外边框颜色的新值
}
int FluentTabView::borderWidth() const
{
    return borderWidthValue; // 返回当前外边框宽度
}
void FluentTabView::setBorderWidth(int width)
{
    width = qMax(0, width); // 边框宽度不能为负数
    if (borderWidthValue == width) {
        return; // 属性未变时不重复重绘和通知
    }
    borderWidthValue = width; // 更新外边框宽度
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    emit borderWidthChanged(width); // 通知外边框宽度的新值
}
int FluentTabView::borderRadius() const
{
    return borderRadiusValue; // 返回当前统一圆角半径
}
void FluentTabView::setBorderRadius(int radius)
{
    radius = qMax(0, radius); // 统一圆角半径不能为负数
    if (borderRadiusValue == radius) {
        return; // 属性未变时不重复重绘和通知
    }
    borderRadiusValue = radius; // 更新统一圆角半径
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    emit borderRadiusChanged(radius); // 通知统一圆角半径的新值
}
QColor FluentTabView::tabBorderColor() const
{
    return tabBorderColorValue; // 返回当前标签边线颜色
}
void FluentTabView::setTabBorderColor(const QColor &color)
{
    const auto previousValue = tabBorderColor(); // 记录原标签边线颜色, 用于判断是否需要通知
    tabBorderColorValue = color; // 更新标签边线颜色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (tabBorderColor() != previousValue) {
        emit tabBorderColorChanged(tabBorderColor()); // 通知标签边线颜色已改变
    }
}
int FluentTabView::tabBorderWidth() const
{
    return tabBorderWidthValue; // 返回当前标签边线宽度
}
void FluentTabView::setTabBorderWidth(int width)
{
    const auto previousValue = tabBorderWidth(); // 记录原标签边线宽度, 用于判断是否需要通知
    tabBorderWidthValue = qMax(0, width); // 标签边线宽度不得小于 0
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (tabBorderWidth() != previousValue) {
        emit tabBorderWidthChanged(tabBorderWidth()); // 通知标签边线宽度已改变
    }
}
int FluentTabView::tabRadius() const
{
    return tabRadiusValue; // 返回当前标签圆角半径
}
void FluentTabView::setTabRadius(int radius)
{
    const auto previousValue = tabRadius(); // 记录原标签圆角半径, 用于判断是否需要通知
    tabRadiusValue = qMax(0, radius); // 标签圆角半径不得小于 0
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (tabRadius() != previousValue) {
        emit tabRadiusChanged(tabRadius()); // 通知标签圆角半径已改变
    }
}
int FluentTabView::textLeftMargin() const
{
    return textLeftMarginValue; // 返回当前标题区域左边距
}
void FluentTabView::setTextLeftMargin(int margin)
{
    const auto previousValue = textLeftMargin(); // 记录原标题区域左边距, 用于判断是否需要通知
    textLeftMarginValue = qMax(0, margin); // 标题区域左边距不得小于 0
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (textLeftMargin() != previousValue) {
        emit textLeftMarginChanged(textLeftMargin()); // 通知标题区域左边距已改变
    }
}
int FluentTabView::textRightMargin() const
{
    return textRightMarginValue; // 返回当前标题区域右边距
}
void FluentTabView::setTextRightMargin(int margin)
{
    const auto previousValue = textRightMargin(); // 记录原标题区域右边距, 用于判断是否需要通知
    textRightMarginValue = qMax(0, margin); // 标题区域右边距不得小于 0
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (textRightMargin() != previousValue) {
        emit textRightMarginChanged(textRightMargin()); // 通知标题区域右边距已改变
    }
}
// 自动增删页面开关: 控制点击加号或关闭按钮时是否同步创建/销毁页面
bool FluentTabView::autoAddRemovePages() const
{
    return autoAddRemovePagesValue; // 返回当前自动增删页面开关
}
void FluentTabView::setAutoAddRemovePages(bool enabled)
{
    const auto previousValue = autoAddRemovePages(); // 记录原自动增删页面开关, 用于判断是否需要通知
    autoAddRemovePagesValue = enabled; // 更新自动增删页面开关
    if (autoAddRemovePages() != previousValue) {
        emit autoAddRemovePagesChanged(autoAddRemovePages()); // 通知自动增删页面开关已改变
    }
}

// 下划线指示器与新增按钮: 读写状态并同步刷新标签栏布局
bool FluentTabView::underlineIndicator() const
{
    return underlineIndicatorValue; // 返回当前下划线显示开关
}
void FluentTabView::setUnderlineIndicator(bool enabled)
{
    const auto previousValue = underlineIndicator(); // 记录原下划线显示开关, 用于判断是否需要通知
    underlineIndicatorValue = enabled; // 更新下划线显示开关
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->underlineMode = enabled; // 让标签栏按下划线开关决定是否绘制滑条
    if (enabled == true) {
        customTabBar->refreshIndicator(); // 停止旧动画并将滑条定位到当前标签
        lastIndicatorIndex = currentIndex(); // 结构变化后重设下一次滑条动画的起始索引
    } else {
        customTabBar->refreshIndicator(); // 停止旧动画并将滑条定位到当前标签
        customTabBar->setIndicatorSpan(QRect()); // 关闭下划线时清除滑条矩形
        lastIndicatorIndex = -1; // 关闭下划线后清除动画起点
    }
    customTabBar->update(); // 重绘标签背景, 标题和滑条
    if (underlineIndicator() != previousValue) {
        emit underlineIndicatorChanged(underlineIndicator()); // 通知下划线显示开关已改变
    }
}

bool FluentTabView::isAddButtonVisible() const
{
    return addButton->isHidden() == false; // 查询显式隐藏标记, 不受父窗口尚未显示影响
}
void FluentTabView::setAddButtonVisible(bool visible)
{
    const auto previousValue = isAddButtonVisible(); // 记录原新增按钮显示状态, 用于判断是否需要通知
    addButton->setVisible(visible); // 更新新增按钮显示状态, 随后重新分配视口宽度
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (isAddButtonVisible() != previousValue) {
        emit addButtonVisibleChanged(isAddButtonVisible()); // 通知新增按钮显示状态已改变
    }
}

// 标签尺寸参数: 高度与最小/最大宽度, 设置后同时刷新标签栏与滚动布局
int FluentTabView::tabHeight() const
{
    return static_cast<FluentTabBar *>(tabBarWidget)->preferredHeight; // 返回实际采用的标签高度
}

void FluentTabView::setTabHeight(int height)
{
    const auto previousValue = tabHeight(); // 记录原标签栏高度, 用于判断是否需要通知
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->preferredHeight = qMax(28, height); // 标签高度至少 28 像素, 为按钮保留可用区域
    tabBarContainer->setFixedHeight(customTabBar->preferredHeight); // 让上方容器高度与标签保持一致
    static_cast<FluentTabBar *>(tabBarWidget)->refreshGeometry(); // 使标签尺寸缓存失效并重新定位滑条
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (tabHeight() != previousValue) {
        emit tabHeightChanged(tabHeight()); // 通知标签栏高度已改变
    }
}

int FluentTabView::minimumTabWidth() const
{
    return static_cast<FluentTabBar *>(tabBarWidget)->minimumWidth; // 返回布局允许的最小标签宽度
}

void FluentTabView::setMinimumTabWidth(int width)
{
    const auto previousValue = minimumTabWidth(); // 记录原标签最小宽度, 用于判断是否需要通知
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    const int previousMaximumWidth = maximumTabWidth(); // 最小宽度变大可能同时抬高最大宽度
    customTabBar->minimumWidth = qMax(48, width); // 最小标签宽度不得低于 48 像素
    customTabBar->maximumWidth =
        qMax(customTabBar->minimumWidth, customTabBar->maximumWidth); // 保持最大宽度不小于最小宽度
    if (maximumTabWidth() != previousMaximumWidth) {
        emit maximumTabWidthChanged(maximumTabWidth()); // 通知最小宽度调整引起的最大宽度变化
    }
    static_cast<FluentTabBar *>(tabBarWidget)->refreshGeometry(); // 使标签尺寸缓存失效并重新定位滑条
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (minimumTabWidth() != previousValue) {
        emit minimumTabWidthChanged(minimumTabWidth()); // 通知标签最小宽度已改变
    }
}

int FluentTabView::maximumTabWidth() const
{
    return static_cast<FluentTabBar *>(tabBarWidget)->maximumWidth; // 返回布局允许的最大标签宽度
}

void FluentTabView::setMaximumTabWidth(int width)
{
    const auto previousValue = maximumTabWidth(); // 记录原标签最大宽度, 用于判断是否需要通知
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->maximumWidth = qMax(customTabBar->minimumWidth, width); // 过小的最大宽度按当前最小宽度处理
    static_cast<FluentTabBar *>(tabBarWidget)->refreshGeometry(); // 使标签尺寸缓存失效并重新定位滑条
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (maximumTabWidth() != previousValue) {
        emit maximumTabWidthChanged(maximumTabWidth()); // 通知最小宽度调整引起的最大宽度变化
    }
}

// 配色方案: 标签栏, 选中/悬停标签, 文字, 强调色与页面背景
QColor FluentTabView::barColor() const
{
    return barColorValue; // 返回当前标签栏背景色
}
void FluentTabView::setBarColor(const QColor &color)
{
    const auto previousValue = barColor(); // 记录原标签栏背景色, 用于判断是否需要通知
    barColorValue = color; // 更新标签栏背景色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (barColor() != previousValue) {
        emit barColorChanged(barColor()); // 通知标签栏背景色已改变
    }
}
QColor FluentTabView::selectedTabColor() const
{
    return selectedTabColorValue; // 返回当前选中标签背景色
}
void FluentTabView::setSelectedTabColor(const QColor &color)
{
    const auto previousValue = selectedTabColor(); // 记录原选中标签背景色, 用于判断是否需要通知
    selectedTabColorValue = color; // 更新选中标签背景色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (selectedTabColor() != previousValue) {
        emit selectedTabColorChanged(selectedTabColor()); // 通知选中标签背景色已改变
    }
}
QColor FluentTabView::hoverTabColor() const
{
    return hoverTabColorValue; // 返回当前悬停标签背景色
}
void FluentTabView::setHoverTabColor(const QColor &color)
{
    const auto previousValue = hoverTabColor(); // 记录原悬停标签背景色, 用于判断是否需要通知
    hoverTabColorValue = color; // 更新悬停标签背景色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (hoverTabColor() != previousValue) {
        emit hoverTabColorChanged(hoverTabColor()); // 通知悬停标签背景色已改变
    }
}
QColor FluentTabView::addButtonColor() const
{
    return addButtonColorValue; // 返回新增按钮符号颜色
}
void FluentTabView::setAddButtonColor(const QColor &color)
{
    const auto previousValue = addButtonColor(); // 记录原符号颜色
    addButtonColorValue = color; // 更新新增按钮符号颜色
    updateAppearance(); // 同步到按钮并重绘
    if (addButtonColor() != previousValue) {
        emit addButtonColorChanged(addButtonColor()); // 通知颜色已改变
    }
}

QColor FluentTabView::closeButtonColor() const
{
    return closeButtonColorValue; // 返回关闭符号颜色
}
void FluentTabView::setCloseButtonColor(const QColor &color)
{
    const auto previousValue = closeButtonColor(); // 记录原符号颜色
    closeButtonColorValue = color; // 更新关闭符号颜色
    updateAppearance(); // 同步到标签栏并重绘
    if (closeButtonColor() != previousValue) {
        emit closeButtonColorChanged(closeButtonColor()); // 通知颜色已改变
    }
}

QColor FluentTabView::scrollButtonColor() const
{
    return scrollButtonColorValue; // 返回切换按钮符号颜色
}
void FluentTabView::setScrollButtonColor(const QColor &color)
{
    const auto previousValue = scrollButtonColor(); // 记录原符号颜色
    scrollButtonColorValue = color; // 更新切换按钮符号颜色
    updateAppearance(); // 同步到按钮并重绘
    if (scrollButtonColor() != previousValue) {
        emit scrollButtonColorChanged(scrollButtonColor()); // 通知颜色已改变
    }
}
QColor FluentTabView::accentColor() const
{
    return accentColorValue; // 返回当前滑条强调色
}
void FluentTabView::setAccentColor(const QColor &color)
{
    const auto previousValue = accentColor(); // 记录原滑条强调色, 用于判断是否需要通知
    accentColorValue = color; // 更新滑条强调色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (accentColor() != previousValue) {
        emit accentColorChanged(accentColor()); // 通知滑条强调色已改变
    }
}
QColor FluentTabView::pageColor() const
{
    return pageColorValue; // 返回当前页面区域背景色
}
void FluentTabView::setPageColor(const QColor &color)
{
    const auto previousValue = pageColor(); // 记录原页面区域背景色, 用于判断是否需要通知
    pageColorValue = color; // 更新页面区域背景色
    updateAppearance(); // 将外观属性应用到标签栏和页面背景
    if (pageColor() != previousValue) {
        emit pageColorChanged(pageColor()); // 通知页面区域背景色已改变
    }
}

// 文字省略模式与图标尺寸: 直接作用于内部标签栏
Qt::TextElideMode FluentTabView::elideMode() const
{
    return tabBarWidget->elideMode(); // 返回标题的省略规则
}
void FluentTabView::setElideMode(Qt::TextElideMode mode)
{
    const auto previousValue = elideMode(); // 记录原标题省略模式, 用于判断是否需要通知
    tabBarWidget->setElideMode(mode); // 将标题省略方式交给内部标签栏
    tabBarWidget->update(); // 重绘标签标题和图标
    if (elideMode() != previousValue) {
        emit elideModeChanged(elideMode()); // 通知标题省略模式已改变
    }
}
QSize FluentTabView::iconSize() const
{
    return tabBarWidget->iconSize(); // 返回内部标签栏使用的图标尺寸
}
void FluentTabView::setIconSize(const QSize &size)
{
    const auto previousValue = iconSize(); // 记录原标签图标尺寸, 用于判断是否需要通知
    tabBarWidget->setIconSize(size); // 设置所有标签使用的图标尺寸
    static_cast<FluentTabBar *>(tabBarWidget)->refreshGeometry(); // 使标签尺寸缓存失效并重新定位滑条
    if (iconSize() != previousValue) {
        emit iconSizeChanged(iconSize()); // 通知标签图标尺寸已改变
    }
}
QTabBar *FluentTabView::tabBar() const
{
    return tabBarWidget; // 提供内部标签栏供调用方查询和扩展
}
QStackedWidget *FluentTabView::stackedWidget() const
{
    return pageStack; // 提供内部页面栈供调用方查询和扩展
}

// 当前项切换: 通过标签栏触发联动, 避免标签与页面栈状态不一致
void FluentTabView::setCurrentIndex(int index)
{
    if (index >= 0 && index < count()) {
        tabBarWidget->setCurrentIndex(index); // 将页面选择同步到对应标签
    }
}

void FluentTabView::setCurrentWidget(QWidget *page)
{
    setCurrentIndex(indexOf(page)); // 将页面指针转换为索引后切换
}

/**
 * 把圆角半径同步给标签栏宿主和页面栈, 由它们用抗锯齿路径绘制圆角背景
 * 独立四角半径优先; 未设置的角(-1)回退到统一 borderRadius
 * 背景使用抗锯齿路径填充, 不设置会裁掉外框圆角的控件遮罩
 */
void FluentTabView::updateCorners()
{
    const auto resolveRadius = [this](int value) -> qreal {
        if (value < 0) {
            value = borderRadiusValue; // 独立圆角为 -1 时回退到统一圆角
        }
        return static_cast<qreal>(qMax(0, value)); // 向背景绘制层提供非负浮点半径
    };
    // 子控件相对外边框缩进 borderWidth, 圆角同步减去该宽度
    const qreal inset = borderWidthValue; // 背景圆角随边框内缩, 避免覆盖外框
    const auto innerRadius = [inset](qreal outerRadius) {
        return qMax<qreal>(0, outerRadius - inset); // 从外框半径扣除边框厚度
    };
    static_cast<SolidBackedWidget *>(tabBarContainer)
        ->setCornerRadii(innerRadius(resolveRadius(topLeftRadius())), innerRadius(resolveRadius(topRightRadius())), 0,
            0); // 标签栏只保留顶部圆角
    static_cast<SolidBackedStack *>(pageStack)->setCornerRadii(0, 0, innerRadius(resolveRadius(bottomLeftRadius())),
        innerRadius(resolveRadius(bottomRightRadius()))); // 页面区只保留底部圆角
    // 外边框本身也需要重绘(属性变化不会自动触发父控件 paintEvent)
    update(); // 请求重绘当前控件
}

// 尺寸变化时同步更新圆角与边框
void FluentTabView::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event); // 先完成基类尺寸变化处理
    updateCorners(); // 按最新尺寸和边框宽度更新背景圆角
}

// 绘制最外层圆角边框, 内部子控件已按边框宽度缩进以免被描边覆盖
void FluentTabView::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event); // 保留 QWidget 的基础绘制处理
    if (borderWidthValue <= 0) {
        return; // 零宽边框不参与绘制
    }
    QPainter painter(this); // 在当前控件上建立绘制上下文
    painter.setRenderHint(QPainter::Antialiasing); // 启用抗锯齿绘制
    const qreal borderThickness = borderWidthValue; // 将整数边框宽度转换为绘制精度
    // 描边居中于路径, 因此把路径内缩半个线宽, 让描边外沿正好贴合控件边界
    const QRectF frame = QRectF(rect()).adjusted(borderThickness / 2.0, borderThickness / 2.0, -borderThickness / 2.0,
        -borderThickness / 2.0); // 居中描边向内收半个线宽
    // 独立四角半径优先, -1 表示回退到统一 borderRadius
    const auto resolveRadius = [this](int value) {
        if (value < 0) {
            value = borderRadiusValue; // 独立圆角为 -1 时回退到统一圆角
        }
        return static_cast<qreal>(value); // 将有效圆角转换为绘制使用的浮点数
    };
    painter.setPen(QPen(borderColorValue, borderThickness)); // 按配置的颜色和宽度描绘外框
    painter.setBrush(Qt::NoBrush); // 外框只描边, 页面背景由子容器填充
    painter.drawPath(roundedCornerPath(frame, resolveRadius(topLeftRadius()), resolveRadius(topRightRadius()),
        resolveRadius(bottomLeftRadius()), resolveRadius(bottomRightRadius()))); // 按四个有效半径描绘外框
}

// 统一同步所有外观配置: 标签栏, 页面容器, 按钮和边框布局
void FluentTabView::updateAppearance()
{
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->selectedColor = selectedTabColorValue; // 同步选中标签背景色
    customTabBar->hoverColor = hoverTabColorValue; // 同步悬停标签背景色
    customTabBar->foregroundColor = tabTextColorValue; // 标签文字色, 仅作用于标题
    customTabBar->closeSymbolColor = closeButtonColorValue; // 关闭符号使用独立颜色
    customTabBar->accentColor = accentColorValue; // 同步导航条滑条颜色
    customTabBar->tabBorderColor = tabBorderColorValue; // 同步标签自身的边线颜色
    customTabBar->tabBorderWidth = tabBorderWidthValue; // 同步标签自身的边线宽度
    customTabBar->tabRadius = tabRadiusValue; // 同步标签顶部圆角
    customTabBar->textLeftMargin = textLeftMarginValue; // 同步标题区域左边距
    customTabBar->textRightMargin = textRightMarginValue; // 同步标题区域右边距
    customTabBar->horizontalAlignment = textHorizontalAlignmentValue; // 同步文字水平对齐
    customTabBar->verticalAlignment = textVerticalAlignmentValue; // 同步文字垂直对齐
    customTabBar->iconPosition = iconTextPositionValue; // 同步图标与文字的相对位置
    if (tabFontOverridden == true) {
        tabBarWidget->setFont(tabFontValue); // 显式设置字体时应用到内部标签栏
    }
    // 最外层边框: 让子控件缩进, 避免它们盖住边框描边
    layout()->setContentsMargins(
        borderWidthValue, borderWidthValue, borderWidthValue, borderWidthValue); // 为外框预留绘制空间
    // 自绘背景色, 避免宿主样式表 / viewport 传播覆盖 palette 导致颜色丢失
    tabBarContainer->setProperty("solidBackground", barColorValue); // 标签栏背景由圆角容器绘制
    pageStack->setProperty("solidBackground", pageColorValue); // 页面背景由页面栈绘制
    tabBarContainer->update(); // 重绘标签栏背景
    pageStack->update(); // 重绘页面区域背景
    // 页面本身保持透明, 页面色由带圆角的页面栈统一绘制, 避免方角盖住圆角
    const QString pageStyle =
        QStringLiteral("QWidget[fluentTabViewPage=\"true\"] { background: transparent; }"); // 选择器仅匹配接管的页面
    pageStack->setStyleSheet(pageStyle); // 仅将带页面标记的控件背景设为透明
    // 各类按钮使用独立符号颜色, 不再跟随标签文字色
    static_cast<StripButton *>(backButton)->symbolColor = scrollButtonColorValue; // 左切换按钮
    static_cast<StripButton *>(forwardButton)->symbolColor = scrollButtonColorValue; // 右切换按钮与左按钮同组
    static_cast<StripButton *>(addButton)->symbolColor = addButtonColorValue; // 新增按钮单独一组
    for (auto *button : {backButton, forwardButton, addButton}) {
        button->update(); // 请求重新绘制
    }
    tabBarContainer->setFixedHeight(tabHeight()); // 初始布局和外观更新使用当前实际高度
    customTabBar->refreshGeometry(); // 更新标签矩形和滑条位置
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    updateCorners(); // 按最新尺寸和边框宽度更新背景圆角
    customTabBar->update(); // 重绘标签背景, 标题和滑条
}

// 标签默认图标: 既支持全局默认, 也支持按页面动态属性单独设置
QPixmap FluentTabView::tabPixmap() const
{
    return tabPixmapValue; // 返回当前默认标签图片
}
void FluentTabView::setTabPixmap(const QPixmap &pixmap)
{
    const auto previousValue = tabPixmap(); // 记录原默认标签图片, 用于判断是否需要通知
    tabPixmapValue = pixmap; // 更新默认标签图片
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    customTabBar->defaultPixmap = pixmap; // 未配置独立图标的标签使用该图片
    customTabBar->refreshGeometry(); // 更新标签矩形和滑条位置
    if (tabPixmap().cacheKey() != previousValue.cacheKey()) {
        emit tabPixmapChanged(tabPixmap()); // 通知默认标签图片已改变
    }
}
void FluentTabView::setTabPixmap(int index, const QPixmap &pixmap)
{
    if (QWidget *page = widget(index); page != nullptr) {
        page->setProperty("tabPixmap", pixmap); // 通过页面属性触发图标同步事件
    }
}
void FluentTabView::updatePageIcon(QWidget *page)
{
    const int index = indexOf(page); // 确认页面仍属于当前标签视图
    if (index < 0) {
        return; // 页面已经移除, 无对应标签可更新
    }
    const QVariant pixmap = page->property("tabPixmap"); // 读取页面独立配置的图片
    QIcon icon; // 没有页面图片时保留空图标, 绘制时回退默认图片
    if (pixmap.isValid() == true) {
        icon = QIcon(qvariant_cast<QPixmap>(pixmap)); // 将页面图片转换为标签图标
    }
    tabBarWidget->setTabIcon(index, icon); // 替换指定标签的独立图标
}
// 事件过滤器: 处理标签栏尺寸变化与页面 tabPixmap 动态属性变化
bool FluentTabView::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == tabBarContainer && event->type() == QEvent::Resize) {
        layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    }
    if (event->type() == QEvent::DynamicPropertyChange) {
        auto *change = static_cast<QDynamicPropertyChangeEvent *>(event); // 读取本次发生变化的动态属性名
        if (change->propertyName() == "tabPixmap") {
            if (auto *page = qobject_cast<QWidget *>(watched); page != nullptr) {
                updatePageIcon(page); // 读取该页面动态属性中的图标
            }
        }
    }
    return QWidget::eventFilter(watched, event); // 未消费的事件继续交给基类处理
}

// 按标签数量和可用宽度排列标签视口, 滚动箭头及新增按钮
void FluentTabView::layoutStrip(bool revealCurrent)
{
    if (layoutInProgress == true) {
        return; // 忽略布局过程自身触发的尺寸事件
    }
    layoutInProgress = true; // 阻止尺寸更新触发嵌套布局
    auto *customTabBar = static_cast<FluentTabBar *>(tabBarWidget); // 访问内部自绘标签栏的配置
    const int rowHeight = tabHeight(); // 标签容器和内部标签栏使用相同高度
    const int top = 8; // 操作按钮与标签顶部留白对齐
    const int buttonHeight = rowHeight - top; // 按钮仅占用顶部留白以下的高度
    const int buttonWidth = 36; // 每个操作按钮固定占用 36 像素宽度
    const int available = qMax(0, tabBarContainer->width() - 8); // 容器左右各保留 4 像素边距
    int addWidth = 0; // 新增按钮隐藏时不预留宽度
    if (isAddButtonVisible() == true) {
        addWidth = buttonWidth; // 新增按钮显示时占用一个按钮宽度
    }
    const bool overflow =
        count() * customTabBar->minimumWidth > qMax(0, available - addWidth); // 最小标签总宽度超出可用空间时启用滚动
    backButton->setVisible(overflow); // 仅在溢出时显示左滚动按钮
    forwardButton->setVisible(overflow); // 仅在溢出时显示右滚动按钮
    int scrollButtonWidth = 0; // 未溢出时不为滚动箭头留空
    if (overflow == true) {
        scrollButtonWidth = buttonWidth; // 溢出时左右两端各预留一个箭头
    }
    const int viewportWidth =
        qMax(0, available - addWidth - 2 * scrollButtonWidth); // 从可用空间扣除新增按钮与两个滚动箭头
    // 溢出时按完整标签分配宽度, 避免视口开头只露出上一项的关闭按钮
    const int visibleSlots = qMax(1, viewportWidth / customTabBar->minimumWidth); // 按最小宽度计算可容纳的完整标签数
    int tabWidth = customTabBar->maximumWidth; // 空标签栏按最大宽度准备新标签槽位
    if (overflow == true) {
        tabWidth = qMax(customTabBar->minimumWidth, viewportWidth / visibleSlots); // 溢出时按完整槽位平分视口宽度
    } else if (count() > 0) {
        tabWidth = qBound(customTabBar->minimumWidth, viewportWidth / count(),
            customTabBar->maximumWidth); // 未溢出时等分空间, 同时遵守宽度上下限
    }
    if (customTabBar->allocatedWidth != tabWidth) {
        customTabBar->allocatedWidth = tabWidth; // 将本次分配的宽度交给标签尺寸提示
        customTabBar->refreshGeometry(); // 更新标签矩形和滑条位置
    }
    const int contentWidth = count() * tabWidth; // 全部标签按等宽排列后的总宽度
    int shownWidth = qMin(viewportWidth, contentWidth); // 标签不足时缩小视口, 让新增按钮紧跟末尾
    if (overflow == true && viewportWidth >= tabWidth) {
        shownWidth = visibleSlots * tabWidth; // 溢出视口尽量只显示完整标签
    }
    const int left = 4 + scrollButtonWidth; // 视口左侧避开容器边距和左箭头
    tabBarViewport->setGeometry(left, 0, shownWidth, rowHeight); // 视口负责裁剪横向超出的标签
    tabBarWidget->resize(contentWidth, rowHeight); // 内部标签栏保留所有标签的完整宽度
    const int maximumOffset = qMax(0, contentWidth - shownWidth); // 滚动最远只能到最后一个标签的右边缘
    scrollOffset = qBound(0, scrollOffset, maximumOffset); // 窗口变宽或标签减少后收回过大的滚动量
    // 切换页面, 增删标签, 调整窗口时确保当前项可见; 箭头仅滚动, 不切换页面
    if (revealCurrent == true && currentIndex() >= 0) {
        const QRect selected = tabBarWidget->tabRect(currentIndex()); // 取得当前选中标签在内容区域中的位置
        if (selected.left() < scrollOffset) {
            scrollOffset = selected.left(); // 选中标签位于左侧裁剪区时显示其左边缘
        } else if (selected.right() >= scrollOffset + shownWidth) {
            scrollOffset = selected.right() + 1 - shownWidth; // 选中标签位于右侧裁剪区时显示其右边缘
        }
        scrollOffset = qBound(0, scrollOffset, maximumOffset); // 窗口变宽或标签减少后收回过大的滚动量
    }
    tabBarWidget->move(-scrollOffset, 0); // 通过平移完整标签栏实现水平滚动
    backButton->setGeometry(4, top, buttonWidth, buttonHeight); // 左箭头固定在视口左侧
    forwardButton->setGeometry(left + shownWidth, top, buttonWidth, buttonHeight); // 右箭头紧贴视口右侧
    addButton->setGeometry(left + shownWidth + scrollButtonWidth, top, buttonWidth,
        buttonHeight); // 新增按钮位于标签视口和右箭头之后
    backButton->setEnabled(scrollOffset > 0); // 已经滚动到最左端时禁用左箭头
    forwardButton->setEnabled(scrollOffset < maximumOffset); // 已经滚动到最右端时禁用右箭头
    layoutInProgress = false; // 本轮布局结束, 允许后续尺寸变化重新布局
}

void FluentTabView::scrollStrip(int direction)
{
    // 每次移动一个标签宽度, 长按按钮可以连续滚动
    scrollOffset +=
        direction * static_cast<FluentTabBar *>(tabBarWidget)->allocatedWidth; // 每次箭头操作移动一个完整标签宽度
    layoutStrip(false); // 只滚动视口, 不将选中标签重新拉回
}

// 字体属性: 默认沿用外层控件字体, 显式设置后才写入内部标签栏
QFont FluentTabView::tabFont() const
{
    if (tabFontOverridden == true) {
        return tabFontValue; // 返回用户显式设置的字体
    }
    return QWidget::font(); // 未显式设置时沿用外层控件字体
}

void FluentTabView::setTabFont(const QFont &font)
{
    const QFont previousFont = tabFont(); // 记录原字体用于判断是否需要通知
    tabFontValue = font; // 保存显式设置的字体
    tabFontOverridden = true; // 之后字号调整与此字体绑定
    tabBarWidget->setFont(font); // 内部标签栏使用新字体绘制标题
    static_cast<FluentTabBar *>(tabBarWidget)->refreshGeometry(); // 字体尺寸变化后重算标签矩形
    layoutStrip(true); // 重新分配标签宽度并确保当前标签可见
    if (tabFont() != previousFont) {
        emit tabFontChanged(tabFont()); // 通知字体已改变
    }
    if (tabFontSize() != previousFont.pointSize()) {
        emit tabFontSizeChanged(tabFontSize()); // 字号随字体变化时一并通知
    }
}

int FluentTabView::tabFontSize() const
{
    return tabFont().pointSize(); // 字号直接取自当前生效字体
}

void FluentTabView::setTabFontSize(int size)
{
    const int boundedSize = qMax(1, size); // 字号至少为 1, 避免无效字体
    if (tabFontSize() == boundedSize) {
        return; // 字号未变时不重复设置
    }
    QFont updatedFont = tabFont(); // 以当前生效字体为基础
    updatedFont.setPointSize(boundedSize); // 只替换号数, 保留字体族与样式
    setTabFont(updatedFont); // 复用字体设置流程完成同步和通知
}

FluentTabViewFont::TextHorizontalAlignment FluentTabView::textHorizontalAlignment() const
{
    return textHorizontalAlignmentValue; // 返回当前文字水平对齐方式
}

void FluentTabView::setTextHorizontalAlignment(TextHorizontalAlignment alignment)
{
    const auto previousValue = textHorizontalAlignment(); // 记录原对齐方式
    textHorizontalAlignmentValue = alignment; // 更新水平对齐配置
    updateAppearance(); // 将新配置同步到内部标签栏并重绘
    if (textHorizontalAlignment() != previousValue) {
        emit textHorizontalAlignmentChanged(textHorizontalAlignment()); // 通知对齐方式已改变
    }
}

FluentTabViewFont::TextVerticalAlignment FluentTabView::textVerticalAlignment() const
{
    return textVerticalAlignmentValue; // 返回当前文字垂直对齐方式
}

void FluentTabView::setTextVerticalAlignment(TextVerticalAlignment alignment)
{
    const auto previousValue = textVerticalAlignment(); // 记录原对齐方式
    textVerticalAlignmentValue = alignment; // 更新垂直对齐配置
    updateAppearance(); // 将新配置同步到内部标签栏并重绘
    if (textVerticalAlignment() != previousValue) {
        emit textVerticalAlignmentChanged(textVerticalAlignment()); // 通知对齐方式已改变
    }
}

FluentTabViewFont::IconTextPosition FluentTabView::iconTextPosition() const
{
    return iconTextPositionValue; // 返回当前图标与文字的相对位置
}

void FluentTabView::setIconTextPosition(IconTextPosition position)
{
    const auto previousValue = iconTextPosition(); // 记录原排布方式
    iconTextPositionValue = position; // 更新图标与文字的排布
    updateAppearance(); // 将新配置同步到内部标签栏并重绘
    if (iconTextPosition() != previousValue) {
        emit iconTextPositionChanged(iconTextPosition()); // 通知排布方式已改变
    }
}

// 标签文字颜色: 只作用于标签标题, 与导航条和按钮符号颜色彼此独立
QColor FluentTabView::tabTextColor() const
{
    return tabTextColorValue; // 返回标签标题颜色
}

void FluentTabView::setTabTextColor(const QColor &color)
{
    const QColor previousValue = tabTextColor(); // 记录原颜色用于判断是否需要通知
    tabTextColorValue = color; // 更新标签标题颜色
    updateAppearance(); // 同步到内部标签栏并重绘
    if (tabTextColor() != previousValue) {
        emit tabTextColorChanged(tabTextColor()); // 通知标题颜色已改变
    }
}
