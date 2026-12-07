// Author: Kaydon
// Copyright (c) 2026 Kaydon.
#ifndef FLUENTPROGRESSBAR_H
#define FLUENTPROGRESSBAR_H

#include <QColor>
#include <QProgressBar>
#include <QRectF>
#include <QSize>
#include <QStyle>

/**
 * 构建运行库时定义 FLUENTPROGRESSBAR_LIBRARY 并导出控件类
 * 应用程序和独立 Designer 插件通过同一头文件导入运行库接口
 */
#if defined(FLUENTPROGRESSBAR_LIBRARY)
#define FLUENTPROGRESSBAR_EXPORT Q_DECL_EXPORT
#else
#define FLUENTPROGRESSBAR_EXPORT Q_DECL_IMPORT
#endif

class QEvent;
class QPaintEvent;

/**
 * 圆角进度条控件, 外观完全由 QSS 决定, 插件只负责修复低百分比时圆角丢失的问题
 * 颜色从 QStyle 的实际绘制结果采样, 圆角从 QSS 的 border-radius 解析
 * 所有属性都可以作为可选覆盖层, 显式设置后优先于 QSS
 */
class FLUENTPROGRESSBAR_EXPORT FluentProgressBar : public QProgressBar
{
    Q_OBJECT

    // 轨道底色, 不显式设置时跟随 QSS 的 background-color
    Q_PROPERTY(QColor trackColor READ trackColor WRITE setTrackColor NOTIFY appearanceChanged)
    // 进度颜色, 不显式设置时跟随 QSS 的 ::chunk background-color
    Q_PROPERTY(QColor progressColor READ progressColor WRITE setProgressColor NOTIFY appearanceChanged)
    // 轨道厚度, 0 表示跟随控件在进度方向上的可用尺寸
    Q_PROPERTY(int barHeight READ barHeight WRITE setBarHeight NOTIFY appearanceChanged)
    // 外侧圆角半径, 不显式设置时跟随 QSS 的 border-radius, QSS 未指定时为 0
    Q_PROPERTY(int cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY appearanceChanged)
    // 低于该百分比时不绘制进度块, 0 表示不隐藏任何正进度
    Q_PROPERTY(qreal hideBelowPercent READ hideBelowPercent WRITE setHideBelowPercent NOTIFY appearanceChanged)

public:
    // 按 QWidget 的父子关系初始化控件并应用默认 QSS
    explicit FluentProgressBar(QWidget *parent = nullptr);

    // 读取轨道底色的显式配置
    QColor trackColor() const;
    // 设置轨道底色, 设置后不再跟随 QSS
    void setTrackColor(const QColor &color);

    // 读取进度颜色的显式配置
    QColor progressColor() const;
    // 设置进度颜色, 设置后不再跟随 QSS
    void setProgressColor(const QColor &color);

    // 读取轨道厚度, 0 表示跟随控件尺寸
    int barHeight() const;
    // 设置轨道厚度, 负数按 0 处理
    void setBarHeight(int height);

    // 读取外侧圆角的显式配置
    int cornerRadius() const;
    // 设置外侧圆角, 设置后不再跟随 QSS 的 border-radius
    void setCornerRadius(int radius);

    // 读取隐藏进度块的百分比阈值
    qreal hideBelowPercent() const;
    // 设置隐藏进度块的百分比阈值, 自动限制到 0 到 100
    void setHideBelowPercent(qreal percent);

    // 返回建议尺寸, 会考虑轨道厚度与当前方向
    QSize sizeHint() const override;
    // 返回最小建议尺寸, 会考虑轨道厚度与当前方向
    QSize minimumSizeHint() const override;

signals:
    // 任一外观属性发生变化
    void appearanceChanged();

protected:
    // 绘制轨道, 进度块与可选文本
    void paintEvent(QPaintEvent *) override;
    // 样式或父控件变化时丢弃缓存, 重新读取 QSS
    void changeEvent(QEvent *event) override;

private:
    // 把当前数值换算为 0.0 到 1.0 的进度比例
    qreal progressRatio() const;
    // 计算当前方向下的轨道矩形
    QRectF buildTrackRect() const;
    // 按方向和翻转策略计算进度块的裁剪矩形
    QRectF buildFillRect(const QRectF &trackGeometry, qreal ratio) const;
    // 取得实际使用的轨道底色
    QColor effectiveTrackColor() const;
    // 取得实际使用的进度颜色
    QColor effectiveProgressColor() const;
    // 取得实际使用的圆角半径
    qreal effectiveCornerRadius(const QRectF &trackGeometry) const;
    // 确保样式缓存已经建立
    void ensureStyleCache() const;
    // 丢弃样式缓存
    void invalidateStyleCache();
    // 离屏绘制指定样式控件元素并采样颜色
    QColor sampleStyleColor(QStyle::ControlElement element, int progress) const;
    // 解析一份样式表中的 border-radius, 未找到返回 -1
    static int parseBorderRadius(const QString &styleSheet, const QString &objectName);

    // 轨道底色的显式配置
    QColor trackColorValue;
    // 进度颜色的显式配置
    QColor progressColorValue;
    // 轨道厚度, 0 表示跟随控件尺寸
    int barHeightValue;
    // 外侧圆角的显式配置
    int cornerRadiusValue;
    // 低于此百分比时不绘制进度块
    qreal hideBelowPercentValue;
    // 轨道底色是否由调用方显式设置
    bool trackColorIsExplicit = false;
    // 进度颜色是否由调用方显式设置
    bool progressColorIsExplicit = false;
    // 外侧圆角是否由调用方显式设置
    bool cornerRadiusIsExplicit = false;
    // 样式缓存是否有效
    mutable bool styleCacheIsValid = false;
    // 缓存的轨道底色
    mutable QColor cachedTrackColor;
    // 缓存的进度颜色
    mutable QColor cachedProgressColor;
    // 缓存的圆角半径, -1 表示 QSS 未指定
    mutable int cachedCornerRadius = -1;
};

#endif // FLUENTPROGRESSBAR_H
