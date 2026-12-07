// Author: Kaydon
// Copyright (c) 2026 Kaydon.
#include "fluentprogressbar.h"

#include <QApplication>
#include <QImage>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QRegularExpression>
#include <QStyleOption>
#include <QString>
#include <QtGlobal>

FluentProgressBar::FluentProgressBar(QWidget *parent)
    : QProgressBar(parent),
      trackColorValue(QStringLiteral("#E8EBF0")),
      progressColorValue(QStringLiteral("#3187CE")),
      barHeightValue(6),
      cornerRadiusValue(0),
      hideBelowPercentValue(0.0)
{
    // 默认隐藏内嵌文字, 保持紧凑外观
    setTextVisible(false);
    // 默认 QSS 与调用方现有样式一致, 用户可以在 Designer 里整体替换
    setStyleSheet(QStringLiteral(
        "QProgressBar { background-color: #E8EBF0; border: none; padding: 0px; border-radius: 3px; }"
        "QProgressBar::chunk { background-color: #3187CE; border: none; border-radius: 3px; }"));
}

QColor FluentProgressBar::trackColor() const
{
    return trackColorValue; // 返回显式配置的轨道底色
}

void FluentProgressBar::setTrackColor(const QColor &color)
{
    if (color.isValid() == false) {
        return; // 无效颜色直接忽略
    }
    if (trackColorIsExplicit == true && trackColorValue == color) {
        return; // 相同颜色不重复通知
    }
    trackColorValue = color; // 记录显式配置的轨道底色
    trackColorIsExplicit = true; // 标记为显式配置, 不再跟随 QSS
    invalidateStyleCache(); // 丢弃缓存以便重新读取样式
    emit appearanceChanged(); // 通知外观参数发生变化
    update(); // 请求重绘轨道
}

QColor FluentProgressBar::progressColor() const
{
    return progressColorValue; // 返回显式配置的进度颜色
}

void FluentProgressBar::setProgressColor(const QColor &color)
{
    if (color.isValid() == false) {
        return; // 无效颜色直接忽略
    }
    if (progressColorIsExplicit == true && progressColorValue == color) {
        return; // 相同颜色不重复通知
    }
    progressColorValue = color; // 记录显式配置的进度颜色
    progressColorIsExplicit = true; // 标记为显式配置, 不再跟随 QSS
    invalidateStyleCache(); // 丢弃缓存以便重新读取样式
    emit appearanceChanged(); // 通知外观参数发生变化
    update(); // 请求重绘进度块
}

int FluentProgressBar::barHeight() const
{
    return barHeightValue; // 0 表示跟随控件尺寸
}

void FluentProgressBar::setBarHeight(int height)
{
    const int normalizedHeight = qMax(0, height); // 负数统一修正为 0
    if (barHeightValue == normalizedHeight) {
        return; // 相同厚度不重复通知
    }
    barHeightValue = normalizedHeight; // 记录新的轨道厚度
    emit appearanceChanged(); // 通知外观参数发生变化
    updateGeometry(); // 让布局重新读取尺寸提示
    update(); // 请求重绘轨道
}

int FluentProgressBar::cornerRadius() const
{
    return cornerRadiusValue; // 返回显式配置的圆角半径
}

void FluentProgressBar::setCornerRadius(int radius)
{
    const int normalizedRadius = qMax(0, radius); // 圆角不允许为负
    if (cornerRadiusIsExplicit == true && cornerRadiusValue == normalizedRadius) {
        return; // 相同半径不重复通知
    }
    cornerRadiusValue = normalizedRadius; // 记录显式配置的圆角半径
    cornerRadiusIsExplicit = true; // 标记为显式配置, 不再跟随 QSS
    invalidateStyleCache(); // 丢弃缓存以便重新读取样式
    emit appearanceChanged(); // 通知外观参数发生变化
    update(); // 请求重绘圆角轮廓
}

qreal FluentProgressBar::hideBelowPercent() const
{
    return hideBelowPercentValue; // 返回隐藏进度块的阈值
}

void FluentProgressBar::setHideBelowPercent(qreal percent)
{
    const qreal normalizedPercent = qBound<qreal>(0.0, percent, 100.0); // 阈值限制在 0 到 100
    if (qFuzzyCompare(hideBelowPercentValue + 1.0, normalizedPercent + 1.0) == true) {
        return; // 近似相等的阈值不重复通知
    }
    hideBelowPercentValue = normalizedPercent; // 记录新的隐藏阈值
    emit appearanceChanged(); // 通知外观参数发生变化
    update(); // 请求重绘进度块
}

QSize FluentProgressBar::sizeHint() const
{
    QSize result = QProgressBar::sizeHint(); // 先继承基类给出的尺寸提示
    if (barHeightValue <= 0) {
        return result; // 0 表示完全沿用基类尺寸
    }
    if (orientation() == Qt::Vertical) {
        result.setWidth(barHeightValue); // 竖向进度条限制宽度
    } else {
        result.setHeight(barHeightValue); // 横向进度条限制高度
    }
    return result; // 返回修正后的尺寸提示
}

QSize FluentProgressBar::minimumSizeHint() const
{
    QSize result = QProgressBar::minimumSizeHint(); // 先继承基类给出的最小尺寸提示
    if (barHeightValue <= 0) {
        return result; // 0 表示完全沿用基类尺寸
    }
    if (orientation() == Qt::Vertical) {
        result.setWidth(barHeightValue); // 竖向进度条限制最小宽度
    } else {
        result.setHeight(barHeightValue); // 横向进度条限制最小高度
    }
    return result; // 返回修正后的最小尺寸提示
}

void FluentProgressBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this); // 在当前控件上绘制
    painter.setRenderHint(QPainter::Antialiasing, true); // 开启抗锯齿让圆角边缘平滑
    painter.setPen(Qt::NoPen); // 不绘制轮廓线

    const QRectF trackGeometry = buildTrackRect(); // 计算实际轨道矩形
    if (trackGeometry.width() <= 0.0 || trackGeometry.height() <= 0.0) {
        return; // 没有可用绘制区域时直接返回
    }

    const qreal radius = effectiveCornerRadius(trackGeometry); // 取得 QSS 指定的圆角半径
    QPainterPath trackPath; // 完整轨道的圆角轮廓
    if (radius > 0.0) {
        trackPath.addRoundedRect(trackGeometry, radius, radius); // 有圆角时生成圆角轮廓
    } else {
        trackPath.addRect(trackGeometry); // 没有圆角时生成矩形轮廓
    }
    painter.fillPath(trackPath, effectiveTrackColor()); // 先绘制轨道底色

    const qreal ratio = progressRatio(); // 取得 0.0 到 1.0 的进度比例
    const qreal percent = ratio * 100.0; // 换算成百分比用于阈值比较
    if (ratio > 0.0 && percent >= hideBelowPercentValue) {
        const QRectF fillRect = buildFillRect(trackGeometry, ratio); // 计算进度块的裁剪矩形
        /**
         * 用完整轨道轮廓做裁剪, 低进度时外侧圆角仍然保留
         * 进度块内侧边缘保持整齐的垂直切面, 不会变成失去圆角的小矩形
         */
        painter.save(); // 保存当前绘制状态
        painter.setClipRect(fillRect); // 只让进度块覆盖裁剪区域
        painter.fillPath(trackPath, effectiveProgressColor()); // 用同一轮廓绘制进度颜色
        painter.restore(); // 恢复绘制状态以便绘制文本
    }

    if (isTextVisible() == true) {
        painter.setPen(palette().color(QPalette::Text)); // 使用当前调色板的文字颜色
        painter.setFont(font()); // 使用控件当前字体
        painter.drawText(contentsRect(), alignment(), text()); // 按既定对齐方式绘制文本
    }
}

void FluentProgressBar::changeEvent(QEvent *event)
{
    // 样式表变化或父控件变化时重新采样 QSS 颜色与圆角
    if (event->type() == QEvent::StyleChange || event->type() == QEvent::ParentChange) {
        invalidateStyleCache(); // 丢弃旧缓存
    }
    QProgressBar::changeEvent(event); // 交回基类处理其余事件
}

qreal FluentProgressBar::progressRatio() const
{
    const qint64 range = static_cast<qint64>(maximum()) - minimum(); // 用 64 位避免极值相减溢出
    if (range <= 0) {
        return 0.0; // 没有有效范围时视为零进度
    }
    const qreal ratio = static_cast<qreal>(static_cast<qint64>(value()) - minimum())
                        / static_cast<qreal>(range); // 把当前数值归一化到 0.0 到 1.0
    return qBound<qreal>(0.0, ratio, 1.0); // 防止越界
}

QRectF FluentProgressBar::buildTrackRect() const
{
    const QRectF content = contentsRect(); // 去掉边框与内边距后的绘制区域
    const bool vertical = orientation() == Qt::Vertical; // 当前是否为竖向进度条
    qreal thickness = 0.0; // 轨道在进度方向垂直轴上的厚度

    if (barHeightValue > 0) {
        thickness = static_cast<qreal>(barHeightValue); // 使用调用方指定的厚度
    } else {
        if (vertical == true) {
            thickness = content.width(); // 竖向时默认占满宽度
        } else {
            thickness = content.height(); // 横向时默认占满高度
        }
    }

    if (vertical == true) {
        thickness = qMin(thickness, content.width()); // 厚度不能超过可用宽度
        return QRectF(content.center().x() - thickness / 2.0, // 轨道在水平方向居中
                      content.top(), // 竖向轨道从顶部开始
                      thickness, // 轨道宽度即厚度
                      content.height()); // 轨道沿高度方向铺满
    }

    thickness = qMin(thickness, content.height()); // 厚度不能超过可用高度
    return QRectF(content.left(), // 横向轨道从左侧开始
                  content.center().y() - thickness / 2.0, // 轨道在竖直方向居中
                  content.width(), // 轨道沿宽度方向铺满
                  thickness); // 轨道高度即厚度
}

QRectF FluentProgressBar::buildFillRect(const QRectF &trackGeometry, qreal ratio) const
{
    QRectF fillRect = trackGeometry; // 从完整轨道矩形出发
    const bool vertical = orientation() == Qt::Vertical; // 当前是否为竖向进度条
    bool growsFromStart = true; // 进度是否从起点方向增长

    if (vertical == true) {
        growsFromStart = invertedAppearance() == false; // 竖向默认从底部向上增长
    } else {
        growsFromStart = layoutDirection() != Qt::RightToLeft; // 横向默认从左向右增长
        if (invertedAppearance() == true) {
            growsFromStart = !growsFromStart; // 翻转外观后反转增长方向
        }
    }

    if (vertical == true) {
        fillRect.setHeight(trackGeometry.height() * ratio); // 竖向裁剪出进度长度
        if (growsFromStart == true) {
            fillRect.moveBottom(trackGeometry.bottom()); // 贴住轨道底部向上增长
        }
    } else {
        fillRect.setWidth(trackGeometry.width() * ratio); // 横向裁剪出进度长度
        if (growsFromStart == false) {
            fillRect.moveRight(trackGeometry.right()); // 贴住轨道右侧向左增长
        }
    }
    return fillRect; // 返回用于裁剪进度块的矩形
}

QColor FluentProgressBar::effectiveTrackColor() const
{
    if (trackColorIsExplicit == true) {
        return trackColorValue; // 显式配置优先于 QSS
    }
    ensureStyleCache(); // 确保缓存已经建立
    return cachedTrackColor; // 返回从 QStyle 采样得到的轨道底色
}

QColor FluentProgressBar::effectiveProgressColor() const
{
    if (progressColorIsExplicit == true) {
        return progressColorValue; // 显式配置优先于 QSS
    }
    ensureStyleCache(); // 确保缓存已经建立
    return cachedProgressColor; // 返回从 QStyle 采样得到的进度颜色
}

qreal FluentProgressBar::effectiveCornerRadius(const QRectF &trackGeometry) const
{
    qreal requestedRadius = 0.0; // 调用方期望的圆角半径
    if (cornerRadiusIsExplicit == true) {
        requestedRadius = static_cast<qreal>(cornerRadiusValue); // 使用显式配置
    } else {
        ensureStyleCache(); // 确保缓存已经建立
        if (cachedCornerRadius > 0) {
            requestedRadius = static_cast<qreal>(cachedCornerRadius); // 使用 QSS 解析出的圆角
        }
    }
    const qreal halfOfShorterSide = qMin(trackGeometry.width(), trackGeometry.height()) / 2.0; // 圆角的几何上限
    return qMin(requestedRadius, halfOfShorterSide); // 保证圆角不超过轨道短边的一半
}

void FluentProgressBar::ensureStyleCache() const
{
    if (styleCacheIsValid == true) {
        return; // 缓存有效时直接返回
    }

    // 离屏绘制空轨道再采样, 得到 QSS 的 background-color
    cachedTrackColor = sampleStyleColor(QStyle::CE_ProgressBarGroove, minimum());
    if (cachedTrackColor.alpha() == 0) {
        cachedTrackColor = trackColorValue; // 采样失败时回退到默认值
    }

    // 用中间进度绘制进度块再采样, 得到 QSS 的 ::chunk background-color
    const int middleProgress = minimum() + (maximum() - minimum()) / 2;
    cachedProgressColor = sampleStyleColor(QStyle::CE_ProgressBarContents, middleProgress);
    if (cachedProgressColor.alpha() == 0) {
        cachedProgressColor = progressColorValue; // 采样失败时回退到默认值
    }

    cachedCornerRadius = -1; // -1 表示各层样式表都没有指定圆角
    const int applicationRadius = parseBorderRadius(qApp->styleSheet(), objectName());
    if (applicationRadius >= 0) {
        cachedCornerRadius = applicationRadius; // 先采用应用级样式表
    }

    // 按从远到近的顺序遍历父控件, 越近的规则优先级越高
    QList<QWidget *> ancestors;
    for (QWidget *ancestor = parentWidget(); ancestor != nullptr; ancestor = ancestor->parentWidget()) {
        ancestors.prepend(ancestor); // 把更远的祖先排到前面
    }
    for (QWidget *ancestor : ancestors) {
        const int ancestorRadius = parseBorderRadius(ancestor->styleSheet(), objectName());
        if (ancestorRadius >= 0) {
            cachedCornerRadius = ancestorRadius; // 采用父控件样式表
        }
    }

    const int selfRadius = parseBorderRadius(styleSheet(), objectName());
    if (selfRadius >= 0) {
        cachedCornerRadius = selfRadius; // 自身样式表优先级最高
    }
    styleCacheIsValid = true; // 标记缓存已经建立
}

void FluentProgressBar::invalidateStyleCache()
{
    styleCacheIsValid = false; // 仅置无效, 下次读取时重新采样
}

QColor FluentProgressBar::sampleStyleColor(QStyle::ControlElement element, int progress) const
{
    const QSize sampleSize = rect().size(); // 采样区域与控件实际尺寸一致
    if (sampleSize.isEmpty() == true) {
        return QColor(); // 尺寸为空时无法采样
    }

    QStyleOptionProgressBar option; // 构造样式选项
    option.initFrom(this); // 继承控件当前的调色板与状态
    option.minimum = minimum(); // 同步范围下限
    option.maximum = maximum(); // 同步范围上限
    option.progress = progress; // 设置用于采样的进度
    option.textVisible = false; // 采样时不需要文字

    QImage image(sampleSize, QImage::Format_ARGB32); // 创建离屏画布
    image.fill(Qt::transparent); // 用透明色填充以便判断采样是否命中
    QPainter painter(&image); // 在离屏画布上绘制
    style()->drawControl(element, &option, &painter, this); // 让当前 QSS 样式绘制指定元素
    painter.end(); // 结束绘制以刷新画布

    const int centerY = image.height() / 2; // 取竖直中心行避开上下圆角
    const int quarterX = image.width() / 4; // 取四分之一处确保落在进度块内部
    const QColor quarterColor = image.pixelColor(quarterX, centerY); // 读取四分之一处像素
    if (quarterColor.alpha() != 0) {
        return quarterColor; // 命中不透明像素时直接返回
    }
    return image.pixelColor(image.width() / 2, centerY); // 否则回退到中心像素
}

int FluentProgressBar::parseBorderRadius(const QString &styleSheet, const QString &objectName)
{
    if (styleSheet.isEmpty() == true) {
        return -1; // 空样式表返回未找到
    }

    int result = -1; // -1 表示尚未找到 border-radius
    const QRegularExpression rulePattern(QStringLiteral("([^{}]+)\\{([^{}]*)\\}")); // 匹配一条样式规则
    QRegularExpressionMatchIterator iterator = rulePattern.globalMatch(styleSheet); // 遍历全部规则
    while (iterator.hasNext() == true) {
        const QRegularExpressionMatch ruleMatch = iterator.next(); // 取得当前规则
        const QString selector = ruleMatch.captured(1).trimmed(); // 取得选择器文本
        // 只考虑可能作用于本控件的规则, 避免误读其它控件的圆角
        bool matchesControl = selector.contains(QStringLiteral("QProgressBar")) ||
                              selector.contains(QStringLiteral("FluentProgressBar")) ||
                              selector == QStringLiteral("*");
        if (objectName.isEmpty() == false) {
            matchesControl = matchesControl || selector.contains(QStringLiteral("#") + objectName); // 对象名选择器
        }
        if (matchesControl == false) {
            continue; // 明显不相关的规则直接跳过
        }

        const QString body = ruleMatch.captured(2); // 取得规则体
        const QRegularExpression radiusPattern(QStringLiteral("border-radius\\s*:\\s*(\\d+(?:\\.\\d+)?)\\s*px")); // 匹配圆角数值
        const QRegularExpressionMatch radiusMatch = radiusPattern.match(body); // 在规则体中查找
        if (radiusMatch.hasMatch() == true) {
            result = radiusMatch.captured(1).toInt(); // 记录最后一条匹配的圆角
        }
    }
    return result; // 返回找到的圆角或 -1
}
