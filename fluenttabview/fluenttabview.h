// Author: Kaydon
// Copyright (c) 2026 Kaydon.
#ifndef FLUENTTABVIEW_H
#define FLUENTTABVIEW_H

/**
 * 构建运行库时定义 FLUENTTABVIEW_LIBRARY 并导出控件类
 * 应用程序和独立 Designer 插件通过同一头文件导入运行库接口
 */
#if defined(FLUENTTABVIEW_LIBRARY)
#define FLUENTTABVIEW_EXPORT Q_DECL_EXPORT
#else
#define FLUENTTABVIEW_EXPORT Q_DECL_IMPORT
#endif

// 基础 Qt 类型: 颜色, 图标, 像素图, 尺寸, 字符串以及通用控件基类
#include <QColor>
#include <QFont>
#include <QHash>
#include <QIcon>
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QVariant>
#include <QWidget>

// 仅在指针/引用场景下使用的类型, 提前声明以减少头文件依赖
class QEvent;
class QPaintEvent;
class QResizeEvent;
class QStackedWidget;
class QTabBar;
class QToolButton;

/**
 * 声明外框颜色, 宽度和圆角属性, 在 Designer 中形成边框分组
 * 独立圆角保存在此层, -1 表示沿用 borderRadius
 */
class FLUENTTABVIEW_EXPORT FluentTabViewBorder : public QWidget
{
    Q_OBJECT

    // 左上角独立圆角, -1 表示使用统一圆角
    Q_PROPERTY(int topLeftRadius READ topLeftRadius WRITE setTopLeftRadius NOTIFY cornerRadiiChanged)
    // 右上角独立圆角, -1 表示使用统一圆角
    Q_PROPERTY(int topRightRadius READ topRightRadius WRITE setTopRightRadius NOTIFY cornerRadiiChanged)
    // 左下角独立圆角, -1 表示使用统一圆角
    Q_PROPERTY(int bottomLeftRadius READ bottomLeftRadius WRITE setBottomLeftRadius NOTIFY cornerRadiiChanged)
    // 右下角独立圆角, -1 表示使用统一圆角
    Q_PROPERTY(int bottomRightRadius READ bottomRightRadius WRITE setBottomRightRadius NOTIFY cornerRadiiChanged)
    // 外边框颜色
    Q_PROPERTY(QColor borderColor READ borderColor WRITE setBorderColor NOTIFY borderColorChanged)
    // 外边框宽度
    Q_PROPERTY(int borderWidth READ borderWidth WRITE setBorderWidth NOTIFY borderWidthChanged)
    // 统一圆角半径, 用于外框及背景轮廓
    Q_PROPERTY(int borderRadius READ borderRadius WRITE setBorderRadius NOTIFY borderRadiusChanged)

public:
    // 按 QWidget 的父子关系初始化边框属性层
    explicit FluentTabViewBorder(QWidget *parent = nullptr) : QWidget(parent)
    {
    }

    // 使用 QWidget 的默认资源释放逻辑
    ~FluentTabViewBorder() override = default;

    // 读取左上角独立圆角
    int topLeftRadius() const
    {
        return topLeftRadiusValue; // -1 表示沿用统一半径
    }
    // 读取右上角独立圆角
    int topRightRadius() const
    {
        return topRightRadiusValue; // -1 表示沿用统一半径
    }
    // 读取左下角独立圆角
    int bottomLeftRadius() const
    {
        return bottomLeftRadiusValue; // -1 表示沿用统一半径
    }
    // 读取右下角独立圆角
    int bottomRightRadius() const
    {
        return bottomRightRadiusValue; // -1 表示沿用统一半径
    }

    // 设置左上角独立圆角, 并发出圆角变化信号以触发背景圆角更新与重绘
    void setTopLeftRadius(int radius)
    {
        radius = qMax(-1, radius); // 仅允许 -1 作为继承圆角的标记
        if (topLeftRadiusValue == radius) {
            return; // 相同数值不重复通知
        }
        topLeftRadiusValue = radius; // 更新左上角独立配置
        emit cornerRadiiChanged(); // 通知外层重算四角背景
    }

    // 设置右上角独立圆角, 并发出圆角变化信号以触发背景圆角更新与重绘
    void setTopRightRadius(int radius)
    {
        radius = qMax(-1, radius); // 仅允许 -1 作为继承圆角的标记
        if (topRightRadiusValue == radius) {
            return; // 相同数值不重复通知
        }
        topRightRadiusValue = radius; // 更新右上角独立配置
        emit cornerRadiiChanged(); // 通知外层重算四角背景
    }

    // 设置左下角独立圆角, 并发出圆角变化信号以触发背景圆角更新与重绘
    void setBottomLeftRadius(int radius)
    {
        radius = qMax(-1, radius); // 仅允许 -1 作为继承圆角的标记
        if (bottomLeftRadiusValue == radius) {
            return; // 相同数值不重复通知
        }
        bottomLeftRadiusValue = radius; // 更新左下角独立配置
        emit cornerRadiiChanged(); // 通知外层重算四角背景
    }

    // 设置右下角独立圆角, 并发出圆角变化信号以触发背景圆角更新与重绘
    void setBottomRightRadius(int radius)
    {
        radius = qMax(-1, radius); // 仅允许 -1 作为继承圆角的标记
        if (bottomRightRadiusValue == radius) {
            return; // 相同数值不重复通知
        }
        bottomRightRadiusValue = radius; // 更新右下角独立配置
        emit cornerRadiiChanged(); // 通知外层重算四角背景
    }

    // 读取外边框颜色
    virtual QColor borderColor() const = 0;
    // 读取外边框宽度
    virtual int borderWidth() const = 0;
    // 读取统一圆角半径
    virtual int borderRadius() const = 0;

signals:
    // 任意一个角的独立圆角发生了变化
    void cornerRadiiChanged();
    // 外边框颜色发生了变化
    void borderColorChanged(const QColor &color);
    // 外边框宽度发生了变化
    void borderWidthChanged(int width);
    // 统一圆角半径发生了变化
    void borderRadiusChanged(int radius);

public slots:
    // 设置外边框颜色
    virtual void setBorderColor(const QColor &color) = 0;
    // 设置外边框宽度
    virtual void setBorderWidth(int width) = 0;
    // 设置统一圆角半径
    virtual void setBorderRadius(int radius) = 0;

private:
    int topLeftRadiusValue = -1; // 左上角独立圆角, -1 表示沿用统一圆角
    int topRightRadiusValue = -1; // 右上角独立圆角, -1 表示沿用统一圆角
    int bottomLeftRadiusValue = -1; // 左下角独立圆角, -1 表示沿用统一圆角
    int bottomRightRadiusValue = -1; // 右下角独立圆角, -1 表示沿用统一圆角
};

/**
 * 外观配置基类
 * 单独声明颜色与标签轮廓属性, Designer 按声明类显示属性分组
 * 后续布局与行为基类继续继承此层, 所有实际读写由 FluentTabView 实现
 * 属性按声明类分组, 公开读写接口由最终控件实现
 */
class FLUENTTABVIEW_EXPORT FluentTabViewAppearance : public FluentTabViewBorder
{
    Q_OBJECT
    // 标签自身的描边颜色
    Q_PROPERTY(QColor tabBorderColor READ tabBorderColor WRITE setTabBorderColor NOTIFY tabBorderColorChanged)
    // 标签自身的描边宽度
    Q_PROPERTY(int tabBorderWidth READ tabBorderWidth WRITE setTabBorderWidth NOTIFY tabBorderWidthChanged)
    // 标签圆角半径
    Q_PROPERTY(int tabRadius READ tabRadius WRITE setTabRadius NOTIFY tabRadiusChanged)
    // 标签栏背景颜色
    Q_PROPERTY(QColor barColor READ barColor WRITE setBarColor NOTIFY barColorChanged)
    // 当前选中标签的背景颜色
    Q_PROPERTY(QColor selectedTabColor READ selectedTabColor WRITE setSelectedTabColor NOTIFY selectedTabColorChanged)
    // 鼠标悬停标签的背景颜色
    Q_PROPERTY(QColor hoverTabColor READ hoverTabColor WRITE setHoverTabColor NOTIFY hoverTabColorChanged)
    // 下划线滑条(导航条)颜色
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY accentColorChanged)
    // 新增标签按钮的符号颜色
    Q_PROPERTY(QColor addButtonColor READ addButtonColor WRITE setAddButtonColor NOTIFY addButtonColorChanged)
    // 标签关闭符号的颜色
    Q_PROPERTY(QColor closeButtonColor READ closeButtonColor WRITE setCloseButtonColor NOTIFY closeButtonColorChanged)
    // 左右切换按钮的符号颜色
    Q_PROPERTY(QColor scrollButtonColor READ scrollButtonColor WRITE setScrollButtonColor NOTIFY scrollButtonColorChanged)
    // 页面区域背景颜色
    Q_PROPERTY(QColor pageColor READ pageColor WRITE setPageColor NOTIFY pageColorChanged)
public:
    // 传递父控件, 不额外持有资源
    explicit FluentTabViewAppearance(QWidget *parent = nullptr) : FluentTabViewBorder(parent)
    {
    }
    // 读取标签描边颜色
    virtual QColor tabBorderColor() const = 0;
    // 读取标签描边宽度
    virtual int tabBorderWidth() const = 0;
    // 读取标签圆角半径
    virtual int tabRadius() const = 0;
    // 读取标签栏背景颜色
    virtual QColor barColor() const = 0;
    // 读取选中标签背景颜色
    virtual QColor selectedTabColor() const = 0;
    // 读取悬停标签背景颜色
    virtual QColor hoverTabColor() const = 0;
    // 读取导航条颜色
    virtual QColor accentColor() const = 0;
    // 读取新增标签按钮的符号颜色
    virtual QColor addButtonColor() const = 0;
    // 读取标签关闭符号的颜色
    virtual QColor closeButtonColor() const = 0;
    // 读取左右切换按钮的符号颜色
    virtual QColor scrollButtonColor() const = 0;
    // 读取页面区域背景颜色
    virtual QColor pageColor() const = 0;
signals:
    // 标签描边颜色发生变化
    void tabBorderColorChanged(const QColor &color);
    // 标签描边宽度发生变化
    void tabBorderWidthChanged(int width);
    // 标签圆角发生变化
    void tabRadiusChanged(int radius);
    // 标签栏背景颜色发生变化
    void barColorChanged(const QColor &color);
    // 选中标签背景颜色发生变化
    void selectedTabColorChanged(const QColor &color);
    // 悬停标签背景颜色发生变化
    void hoverTabColorChanged(const QColor &color);
    // 导航条颜色发生变化
    void accentColorChanged(const QColor &color);
    // 新增按钮符号颜色发生变化
    void addButtonColorChanged(const QColor &color);
    // 关闭符号颜色发生变化
    void closeButtonColorChanged(const QColor &color);
    // 切换按钮符号颜色发生变化
    void scrollButtonColorChanged(const QColor &color);
    // 页面背景颜色发生变化
    void pageColorChanged(const QColor &color);
public slots:
    // 设置标签描边颜色
    virtual void setTabBorderColor(const QColor &color) = 0;
    // 设置标签描边宽度
    virtual void setTabBorderWidth(int width) = 0;
    // 设置标签圆角半径
    virtual void setTabRadius(int radius) = 0;
    // 设置标签栏背景颜色
    virtual void setBarColor(const QColor &color) = 0;
    // 设置选中标签背景颜色
    virtual void setSelectedTabColor(const QColor &color) = 0;
    // 设置悬停标签背景颜色
    virtual void setHoverTabColor(const QColor &color) = 0;
    // 设置导航条颜色
    virtual void setAccentColor(const QColor &color) = 0;
    // 设置新增标签按钮的符号颜色
    virtual void setAddButtonColor(const QColor &color) = 0;
    // 设置标签关闭符号的颜色
    virtual void setCloseButtonColor(const QColor &color) = 0;
    // 设置左右切换按钮的符号颜色
    virtual void setScrollButtonColor(const QColor &color) = 0;
    // 设置页面区域背景颜色
    virtual void setPageColor(const QColor &color) = 0;
};

// 属性按声明类分组, 公开读写接口由最终控件实现
class FLUENTTABVIEW_EXPORT FluentTabViewLayout : public FluentTabViewAppearance
{
    Q_OBJECT
    // 标签栏高度
    Q_PROPERTY(int tabHeight READ tabHeight WRITE setTabHeight NOTIFY tabHeightChanged)
    // 单个标签的最小宽度
    Q_PROPERTY(int minimumTabWidth READ minimumTabWidth WRITE setMinimumTabWidth NOTIFY minimumTabWidthChanged)
    // 单个标签的最大宽度
    Q_PROPERTY(int maximumTabWidth READ maximumTabWidth WRITE setMaximumTabWidth NOTIFY maximumTabWidthChanged)
    // 标签文字左侧内边距
    Q_PROPERTY(int textLeftMargin READ textLeftMargin WRITE setTextLeftMargin NOTIFY textLeftMarginChanged)
    // 标签文字右侧内边距
    Q_PROPERTY(int textRightMargin READ textRightMargin WRITE setTextRightMargin NOTIFY textRightMarginChanged)
    // 标签文字的省略模式
    Q_PROPERTY(Qt::TextElideMode elideMode READ elideMode WRITE setElideMode NOTIFY elideModeChanged)
    // 标签图标尺寸
    Q_PROPERTY(QSize iconSize READ iconSize WRITE setIconSize NOTIFY iconSizeChanged)
    // 未显式设置图标时使用的默认图标
    Q_PROPERTY(QPixmap tabPixmap READ tabPixmap WRITE setTabPixmap NOTIFY tabPixmapChanged)
public:
    // 传递父控件, 不额外持有资源
    explicit FluentTabViewLayout(QWidget *parent = nullptr) : FluentTabViewAppearance(parent)
    {
    }
    // 读取标签栏高度
    virtual int tabHeight() const = 0;
    // 读取标签最小宽度
    virtual int minimumTabWidth() const = 0;
    // 读取标签最大宽度
    virtual int maximumTabWidth() const = 0;
    // 读取标签文字左内边距
    virtual int textLeftMargin() const = 0;
    // 读取标签文字右内边距
    virtual int textRightMargin() const = 0;
    // 读取文字省略模式
    virtual Qt::TextElideMode elideMode() const = 0;
    // 读取标签图标尺寸
    virtual QSize iconSize() const = 0;
    // 读取默认标签图标
    virtual QPixmap tabPixmap() const = 0;
signals:
    // 标签栏高度发生变化
    void tabHeightChanged(int height);
    // 标签最小宽度发生变化
    void minimumTabWidthChanged(int width);
    // 标签最大宽度发生变化
    void maximumTabWidthChanged(int width);
    // 标签文字左内边距发生变化
    void textLeftMarginChanged(int margin);
    // 标签文字右内边距发生变化
    void textRightMarginChanged(int margin);
    // 文字省略模式发生变化
    void elideModeChanged(Qt::TextElideMode mode);
    // 图标尺寸发生变化
    void iconSizeChanged(const QSize &size);
    // 默认标签图标发生变化
    void tabPixmapChanged(const QPixmap &pixmap);
public slots:
    // 设置标签栏高度
    virtual void setTabHeight(int height) = 0;
    // 设置标签最小宽度
    virtual void setMinimumTabWidth(int width) = 0;
    // 设置标签最大宽度
    virtual void setMaximumTabWidth(int width) = 0;
    // 设置标签文字左内边距
    virtual void setTextLeftMargin(int margin) = 0;
    // 设置标签文字右内边距
    virtual void setTextRightMargin(int margin) = 0;
    // 设置文字省略模式
    virtual void setElideMode(Qt::TextElideMode mode) = 0;
    // 设置标签图标尺寸
    virtual void setIconSize(const QSize &size) = 0;
    // 设置默认标签图标
    virtual void setTabPixmap(const QPixmap &pixmap) = 0;
    // 设置指定页面对应的标签图标
    virtual void setTabPixmap(int index, const QPixmap &pixmap) = 0;
};

class FLUENTTABVIEW_EXPORT FluentTabViewBehavior : public FluentTabViewLayout
{
    Q_OBJECT

    // 标签是否显示关闭按钮
    Q_PROPERTY(bool tabsClosable READ tabsClosable WRITE setTabsClosable NOTIFY tabsClosableChanged)
    // 标签是否允许拖动排序
    Q_PROPERTY(bool tabsMovable READ tabsMovable WRITE setTabsMovable NOTIFY tabsMovableChanged)
    // 点击加号或关闭按钮时是否自动增删页面
    Q_PROPERTY(
        bool autoAddRemovePages READ autoAddRemovePages WRITE setAutoAddRemovePages NOTIFY autoAddRemovePagesChanged)
    // 是否启用底部下划线滑动指示器
    Q_PROPERTY(
        bool underlineIndicator READ underlineIndicator WRITE setUnderlineIndicator NOTIFY underlineIndicatorChanged)
    // 新增标签按钮是否可见
    Q_PROPERTY(bool addButtonVisible READ isAddButtonVisible WRITE setAddButtonVisible NOTIFY addButtonVisibleChanged)

public:
    // 初始化行为属性层及其继承的布局配置
    explicit FluentTabViewBehavior(QWidget *parent = nullptr) : FluentTabViewLayout(parent)
    {
    }

    // 使用继承链的默认资源释放逻辑
    ~FluentTabViewBehavior() override = default;

    // 读取标签关闭按钮的显示状态
    virtual bool tabsClosable() const = 0;
    // 读取标签是否可拖动
    virtual bool tabsMovable() const = 0;
    // 读取自动增删页面开关
    virtual bool autoAddRemovePages() const = 0;
    // 读取下划线指示器是否启用
    virtual bool underlineIndicator() const = 0;
    // 读取新增按钮是否可见
    virtual bool isAddButtonVisible() const = 0;
    // 读取内部标签栏指针
    virtual QTabBar *tabBar() const = 0;
    // 读取内部页面栈指针
    virtual QStackedWidget *stackedWidget() const = 0;

signals:
    // 当前标签索引发生变化
    void currentChanged(int index);
    // 用户请求关闭指定标签
    void tabCloseRequested(int index);
    // 标签从 from 位置移动到 to 位置
    void tabMoved(int from, int to);
    // 用户请求新增标签
    void addTabRequested();
    // 关闭按钮显示状态发生变化
    void tabsClosableChanged(bool closable);
    // 标签可拖动状态发生变化
    void tabsMovableChanged(bool movable);
    // 自动增删页面开关发生变化
    void autoAddRemovePagesChanged(bool enabled);
    // 下划线指示器开关发生变化
    void underlineIndicatorChanged(bool enabled);
    // 新增按钮可见性发生变化
    void addButtonVisibleChanged(bool visible);

public slots:
    // 设置标签关闭按钮的显示状态
    virtual void setTabsClosable(bool closable) = 0;
    // 设置标签是否可拖动
    virtual void setTabsMovable(bool movable) = 0;
    // 设置是否自动增删页面
    virtual void setAutoAddRemovePages(bool enabled) = 0;
    // 设置是否启用下划线指示器
    virtual void setUnderlineIndicator(bool enabled) = 0;
    // 设置新增按钮是否可见
    virtual void setAddButtonVisible(bool visible) = 0;
    // 切换当前标签索引
    virtual void setCurrentIndex(int index) = 0;
    // 切换到指定页面
    virtual void setCurrentWidget(QWidget *page) = 0;
};

// 标签文字与图标排布配置, 单独成组便于 Designer 集中编辑字体相关属性
class FLUENTTABVIEW_EXPORT FluentTabViewFont : public FluentTabViewBehavior
{
    Q_OBJECT
public:
    // 文字在标签内的水平对齐方式, 注册后可在 Designer 下拉框选择
    enum TextHorizontalAlignment
    {
        HorizontalLeft, // 文字靠左对齐, 默认排布
        HorizontalCenter, // 文字水平居中
        HorizontalRight // 文字靠右对齐
    };
    Q_ENUM(TextHorizontalAlignment)

    // 文字在标签内的垂直对齐方式, 注册后可在 Designer 下拉框选择
    enum TextVerticalAlignment
    {
        VerticalTop, // 文字靠上对齐
        VerticalCenter, // 文字垂直居中, 默认排布
        VerticalBottom // 文字靠下对齐
    };
    Q_ENUM(TextVerticalAlignment)

    // 图标相对文字的四种排布方式, 注册后可在 Designer 下拉框选择
    enum IconTextPosition
    {
        IconBeforeText, // 图标在文字左侧, 默认排布
        IconAfterText, // 图标在文字右侧
        IconAboveText, // 图标在文字上方
        IconBelowText // 图标在文字下方
    };
    Q_ENUM(IconTextPosition)

    // 标签文字颜色, 只作用于标签标题, 不影响导航条和各类按钮
    Q_PROPERTY(QColor tabTextColor READ tabTextColor WRITE setTabTextColor NOTIFY tabTextColorChanged)
    // 标签文字使用的字体, 设置后统一作用于内部标签栏
    Q_PROPERTY(QFont tabFont READ tabFont WRITE setTabFont NOTIFY tabFontChanged)
    // 字体号数单独暴露, 便于在 Designer 中只调整字号
    Q_PROPERTY(int tabFontSize READ tabFontSize WRITE setTabFontSize NOTIFY tabFontSizeChanged)
    // 文字在标签内的水平对齐方式
    Q_PROPERTY(TextHorizontalAlignment textHorizontalAlignment READ textHorizontalAlignment WRITE setTextHorizontalAlignment NOTIFY textHorizontalAlignmentChanged)
    // 文字在标签内的垂直对齐方式
    Q_PROPERTY(TextVerticalAlignment textVerticalAlignment READ textVerticalAlignment WRITE setTextVerticalAlignment NOTIFY textVerticalAlignmentChanged)
    // 图标与文字的相对位置
    Q_PROPERTY(IconTextPosition iconTextPosition READ iconTextPosition WRITE setIconTextPosition NOTIFY iconTextPositionChanged)

    // 初始化字体属性层及其继承的行为配置
    explicit FluentTabViewFont(QWidget *parent = nullptr) : FluentTabViewBehavior(parent)
    {
    }

    // 使用继承链的默认资源释放逻辑
    ~FluentTabViewFont() override = default;

    // 读取标签文字颜色
    virtual QColor tabTextColor() const = 0;
    // 读取当前标签文字字体
    virtual QFont tabFont() const = 0;
    // 读取当前字体号数
    virtual int tabFontSize() const = 0;
    // 读取文字水平对齐方式
    virtual TextHorizontalAlignment textHorizontalAlignment() const = 0;
    // 读取文字垂直对齐方式
    virtual TextVerticalAlignment textVerticalAlignment() const = 0;
    // 读取图标与文字的相对位置
    virtual IconTextPosition iconTextPosition() const = 0;

signals:
    // 标签文字颜色发生变化
    void tabTextColorChanged(const QColor &color);
    // 标签文字字体发生变化
    void tabFontChanged(const QFont &font);
    // 字体号数发生变化
    void tabFontSizeChanged(int size);
    // 文字水平对齐方式发生变化
    void textHorizontalAlignmentChanged(TextHorizontalAlignment alignment);
    // 文字垂直对齐方式发生变化
    void textVerticalAlignmentChanged(TextVerticalAlignment alignment);
    // 图标与文字的相对位置发生变化
    void iconTextPositionChanged(IconTextPosition position);

public slots:
    // 设置标签文字颜色, 只作用于标签标题
    virtual void setTabTextColor(const QColor &color) = 0;
    // 设置标签文字字体并同步到内部标签栏
    virtual void setTabFont(const QFont &font) = 0;
    // 只调整字体号数, 字体其余属性保持不变
    virtual void setTabFontSize(int size) = 0;
    // 设置文字水平对齐方式
    virtual void setTextHorizontalAlignment(TextHorizontalAlignment alignment) = 0;
    // 设置文字垂直对齐方式
    virtual void setTextVerticalAlignment(TextVerticalAlignment alignment) = 0;
    // 设置图标与文字的相对位置
    virtual void setIconTextPosition(IconTextPosition position) = 0;
};

/**
 * 组合标签栏与页面栈, 提供页面增删, 切换, 拖动排序和滚动
 * 属性按边框, 外观, 布局, 行为与字体分组, 此类负责具体读写和内部同步
 */
class FLUENTTABVIEW_EXPORT FluentTabView : public FluentTabViewFont
{
    Q_OBJECT

    // 当前页面索引支持 Designer 保存和恢复
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentChanged)
    // 页面数量仅用于查询
    Q_PROPERTY(int count READ count STORED false)
    // 当前页标签文字, 供 Designer 属性编辑器直接编辑, 真正名称保存在页面 windowTitle 中
    // STORED false 避免单独写入 ui 文件, 防止与页面标题形成两份数据
    Q_PROPERTY(QString pageTitle READ pageTitle WRITE setPageTitle NOTIFY pageTitleChanged STORED false)

public:
    // 构造函数: 创建标签栏, 滚动按钮和页面栈, 并完成初始布局与配色
    explicit FluentTabView(QWidget *parent = nullptr);

    // 析构前解除页面监听, 避免子对象销毁时访问已经释放的成员
    ~FluentTabView() override;

    /**
     * 在末尾追加页面, 页面由内部页面栈持有
     * @param page 待加入的页面, 空指针会被拒绝
     * @param text 标签标题
     * @return 新标签索引, 页面无效时返回 -1, 已存在时返回原索引
     */
    int addTab(QWidget *page, const QString &text);
    /**
     * 在末尾追加带图标的页面
     * @param page 待加入的页面
     * @param icon 独立标签图标, 空图标允许页面或默认图片回退
     * @param text 标签标题
     * @return 新标签索引, 页面无效时返回 -1, 已存在时返回原索引
     */
    int addTab(QWidget *page, const QIcon &icon, const QString &text);
    // 追加页面, 标题优先取页面自身的 windowTitle
    void addPage(QWidget *page);
    // 在指定位置插入页面, 标题优先取页面自身的 windowTitle
    void insertPage(int index, QWidget *page);
    /**
     * 供 Designer 移除页面, 保留页面对象以支持撤销
     * @param index 待移除的页面索引, 越界时无操作
     */
    void removePage(int index);
    /**
     * 在指定位置插入页面, 保持原选中页面不变
     * @param index 插入位置, 越界时限制到 0 至当前数量
     * @param page 待加入的页面
     * @param text 标签标题
     * @return 实际插入索引, 页面无效时返回 -1, 已存在时返回原索引
     */
    int insertTab(int index, QWidget *page, const QString &text);
    /**
     * 在指定位置插入带图标的页面
     * @param index 插入位置, 越界时限制到 0 至当前数量
     * @param page 待加入的页面
     * @param icon 独立标签图标
     * @param text 标签标题
     * @return 实际插入索引, 页面无效时返回 -1, 已存在时返回原索引
     */
    int insertTab(int index, QWidget *page, const QIcon &icon, const QString &text);
    /**
     * 移除标签并取出页面, 恢复原背景标记, 页面保持隐藏且父对象不变
     * @param index 待取出的页面索引
     * @return 未销毁的页面指针, 索引无效时返回空指针
     */
    QWidget *takeTab(int index);
    /**
     * 移除标签及对应页面
     * @param index 待移除的标签索引
     * @param deletePage 为 true 时延迟销毁页面, 为 false 时保留父对象和页面
     */
    void removeTab(int index, bool deletePage = true);
    /**
     * 按相同的页面所有权策略清空全部标签
     * @param deletePages 为 true 时延迟销毁页面, 为 false 时保留隐藏页面
     */
    void clear(bool deletePages = true);
    /**
     * 把标签从原位置移动到目标位置, 页面栈顺序随标签同步
     * @param from 原标签索引
     * @param to 目标标签索引, 越界时限制到有效范围
     */
    void moveTab(int from, int to);

    // 读取指定位置的页面指针
    QWidget *widget(int index) const;
    // 读取指定页面所在的索引
    int indexOf(const QWidget *page) const;
    // 读取标签总数
    int count() const;
    // 读取当前标签索引
    int currentIndex() const;
    // 读取当前页面指针
    QWidget *currentWidget() const;
    // 读取指定标签的文字
    QString tabText(int index) const;
    // 设置指定标签的文字, 同时把标题同步到对应页面, 保证 Designer 改名后能持久化
    void setTabText(int index, const QString &text);
    // 读取当前页标题, 供 Designer 属性编辑器显示为可编辑的假属性
    QString pageTitle() const;
    // 设置当前页标题, 内部转调 setTabText 完成标签与页面同步
    void setPageTitle(const QString &title);
    // 读取指定标签的图标
    QIcon tabIcon(int index) const;
    // 设置指定标签的图标
    void setTabIcon(int index, const QIcon &icon);
    // 读取指定标签是否可用
    bool isTabEnabled(int index) const;
    // 设置指定标签是否可用
    void setTabEnabled(int index, bool enabled);

    // 读取关闭按钮显示状态
    bool tabsClosable() const override;
    // 读取标签是否可拖动
    bool tabsMovable() const override;
    // 读取自动增删页面开关
    bool autoAddRemovePages() const override;
    // 读取下划线指示器开关
    bool underlineIndicator() const override;
    // 读取新增按钮可见性
    bool isAddButtonVisible() const override;
    // 读取标签栏高度
    int tabHeight() const override;
    // 读取标签最小宽度
    int minimumTabWidth() const override;
    // 读取标签最大宽度
    int maximumTabWidth() const override;
    // 读取标签描边颜色
    QColor tabBorderColor() const override;
    // 读取标签描边宽度
    int tabBorderWidth() const override;
    // 读取标签圆角
    int tabRadius() const override;
    // 读取文字左内边距
    int textLeftMargin() const override;
    // 读取文字右内边距
    int textRightMargin() const override;
    // 读取标签栏背景色
    QColor barColor() const override;
    // 读取选中标签背景色
    QColor selectedTabColor() const override;
    // 读取悬停标签背景色
    QColor hoverTabColor() const override;
    // 读取导航条颜色
    QColor accentColor() const override;
    // 读取新增按钮符号颜色
    QColor addButtonColor() const override;
    // 读取关闭符号颜色
    QColor closeButtonColor() const override;
    // 读取切换按钮符号颜色
    QColor scrollButtonColor() const override;
    // 读取页面背景色
    QColor pageColor() const override;
    // 读取文字省略模式
    Qt::TextElideMode elideMode() const override;
    // 读取图标尺寸
    QSize iconSize() const override;
    // 读取默认标签图标
    QPixmap tabPixmap() const override;
    // 读取内部标签栏指针
    QTabBar *tabBar() const override;
    // 读取内部页面栈指针
    QStackedWidget *stackedWidget() const override;

    // 读取外边框颜色
    QColor borderColor() const override;
    // 读取外边框宽度
    int borderWidth() const override;
    // 读取统一圆角
    int borderRadius() const override;

    // 读取标签文字颜色
    QColor tabTextColor() const override;
    // 读取标签文字字体
    QFont tabFont() const override;
    // 读取标签字体号数
    int tabFontSize() const override;
    // 读取文字水平对齐方式
    TextHorizontalAlignment textHorizontalAlignment() const override;
    // 读取文字垂直对齐方式
    TextVerticalAlignment textVerticalAlignment() const override;
    // 读取图标与文字的相对位置
    IconTextPosition iconTextPosition() const override;

    // 当页面携带 tabPixmap 属性变化时, 同步刷新对应标签图标
    void updatePageIcon(QWidget *page);

signals:
    // 标签文字发生变化, Designer 借此刷新当前页属性并把标题写入 ui 文件
    void pageTitleChanged(const QString &title);

public slots:
    // 切换当前标签
    void setCurrentIndex(int index) override;
    // 切换到指定页面
    void setCurrentWidget(QWidget *page) override;

    // 设置关闭按钮显示状态
    void setTabsClosable(bool closable) override;
    // 设置标签是否可拖动
    void setTabsMovable(bool movable) override;
    // 设置是否自动增删页面
    void setAutoAddRemovePages(bool enabled) override;
    // 设置下划线指示器开关
    void setUnderlineIndicator(bool enabled) override;
    // 设置新增按钮可见性
    void setAddButtonVisible(bool visible) override;
    // 设置标签栏高度
    void setTabHeight(int height) override;
    // 设置标签最小宽度
    void setMinimumTabWidth(int width) override;
    // 设置标签最大宽度
    void setMaximumTabWidth(int width) override;
    // 设置标签描边颜色
    void setTabBorderColor(const QColor &color) override;
    // 设置标签描边宽度
    void setTabBorderWidth(int width) override;
    // 设置标签圆角
    void setTabRadius(int radius) override;
    // 设置文字左内边距
    void setTextLeftMargin(int margin) override;
    // 设置文字右内边距
    void setTextRightMargin(int margin) override;
    // 设置标签栏背景色
    void setBarColor(const QColor &color) override;
    // 设置选中标签背景色
    void setSelectedTabColor(const QColor &color) override;
    // 设置悬停标签背景色
    void setHoverTabColor(const QColor &color) override;
    // 设置导航条颜色
    void setAccentColor(const QColor &color) override;
    // 设置新增按钮符号颜色
    void setAddButtonColor(const QColor &color) override;
    // 设置关闭符号颜色
    void setCloseButtonColor(const QColor &color) override;
    // 设置切换按钮符号颜色
    void setScrollButtonColor(const QColor &color) override;
    // 设置页面背景色
    void setPageColor(const QColor &color) override;
    // 设置文字省略模式
    void setElideMode(Qt::TextElideMode mode) override;
    // 设置图标尺寸
    void setIconSize(const QSize &size) override;
    // 设置默认标签图标
    void setTabPixmap(const QPixmap &pixmap) override;
    // 设置指定页面的标签图标
    void setTabPixmap(int index, const QPixmap &pixmap) override;

    // 设置外边框颜色
    void setBorderColor(const QColor &color) override;
    // 设置外边框宽度
    void setBorderWidth(int width) override;
    // 设置统一圆角
    void setBorderRadius(int radius) override;

    // 设置标签文字颜色
    void setTabTextColor(const QColor &color) override;
    // 设置标签文字字体
    void setTabFont(const QFont &font) override;
    // 设置标签字体号数
    void setTabFontSize(int size) override;
    // 设置文字水平对齐方式
    void setTextHorizontalAlignment(TextHorizontalAlignment alignment) override;
    // 设置文字垂直对齐方式
    void setTextVerticalAlignment(TextVerticalAlignment alignment) override;
    // 设置图标与文字的相对位置
    void setIconTextPosition(IconTextPosition position) override;

protected:
    // 尺寸变化时重新计算四角背景轮廓
    void resizeEvent(QResizeEvent *event) override;
    // 绘制最外层圆角边框
    void paintEvent(QPaintEvent *event) override;
    // 监听标签栏尺寸变化和页面动态属性变化
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    // 根据四角半径更新标签栏宿主与页面栈的圆角背景, 并刷新外边框
    void updateCorners();
    /**
     * 按当前可用宽度布局标签视口和操作按钮
     * @param revealCurrent 为 true 时将选中标签滚动至视口内
     */
    void layoutStrip(bool revealCurrent);
    // 按一个标签宽度向左或向右滚动标签条
    void scrollStrip(int direction);
    // 把所有外观配置同步到内部标签栏和页面容器
    void updateAppearance();

private:
    // 初始化内部控件布局和按钮属性
    void initializeLayout();
    // 建立标签栏和页面栈的同步连接
    void connectInteractions();
    // 保存接管前的页面标记, 取出页面时恢复
    QHash<QWidget *, QVariant> originalPageMarkers;
    QWidget *tabBarContainer = nullptr; // 标签栏宿主容器, 负责绘制标签栏背景
    QWidget *tabBarViewport = nullptr; // 标签条视口, 负责裁剪横向溢出的标签
    QTabBar *tabBarWidget = nullptr; // 内部标签栏
    QToolButton *backButton = nullptr; // 向左滚动按钮
    QToolButton *forwardButton = nullptr; // 向右滚动按钮
    QToolButton *addButton = nullptr; // 新增标签按钮
    QStackedWidget *pageStack = nullptr; // 页面栈, 按标签顺序存放页面

    QColor borderColorValue = QColor(70, 85, 90, 45); // 外边框颜色
    int borderWidthValue = 1; // 外边框宽度
    int borderRadiusValue = 8; // 统一圆角半径
    QColor tabBorderColorValue = QColor(70, 85, 90, 45); // 标签描边颜色
    int tabBorderWidthValue = 0; // 标签描边宽度, 0 表示不绘制
    int tabRadiusValue = 8; // 标签圆角半径
    int textLeftMarginValue = 12; // 标签文字左侧内边距
    int textRightMarginValue = 10; // 标签文字右侧内边距
    bool autoAddRemovePagesValue = true; // 点击加号或关闭按钮时是否自动增删页面
    bool underlineIndicatorValue = false; // 是否启用下划线滑动指示器
    QPixmap tabPixmapValue; // 未显式设置图标时使用的默认图片
    QColor tabTextColorValue = QColor(25, 26, 26); // 标签文字颜色 #191A1A, 只作用于标题
    QFont tabFontValue; // 标签文字字体, 默认继承控件字体
    bool tabFontOverridden = false; // 是否显式设置过字体, 未设置时沿用外层控件字体
    TextHorizontalAlignment textHorizontalAlignmentValue = HorizontalLeft; // 文字水平对齐, 默认靠左
    TextVerticalAlignment textVerticalAlignmentValue = VerticalCenter; // 文字垂直对齐, 默认居中
    IconTextPosition iconTextPositionValue = IconBeforeText; // 图标与文字的相对位置, 默认图标在左
    // 初始颜色采用浅色标签栏配色
    QColor barColorValue = QColor(204, 222, 236); // 标签栏背景颜色 #CCDEEC
    QColor selectedTabColorValue = QColor(240, 245, 249); // 选中标签背景颜色 #F0F5F9
    QColor hoverTabColorValue = QColor(197, 212, 227); // 悬停标签背景颜色 #C5D4E3
    QColor accentColorValue = QColor(0, 120, 212); // 导航条颜色, 用于下划线滑条
    QColor addButtonColorValue = QColor(25, 26, 26); // 新增按钮符号颜色
    QColor closeButtonColorValue = QColor(25, 26, 26); // 关闭符号颜色
    QColor scrollButtonColorValue = QColor(25, 26, 26); // 左右切换按钮符号颜色
    QColor pageColorValue = QColor(240, 245, 249); // 页面区域背景颜色 #F0F5F9

    bool layoutInProgress = false; // 防止布局过程中递归调用 layoutStrip
    int scrollOffset = 0; // 标签条当前横向滚动偏移量
    int lastIndicatorIndex = -1; // 上一次下划线滑条所在的标签索引
};

#endif // FLUENTTABVIEW_H
