#ifndef ISCENE_H
#define ISCENE_H

#include <QString>
#include <QWidget>

/**
 * @brief 所有场景必须实现的抽象接口
 * 用于实现左侧导航切换右侧内容的插件化架构
 */
class IScene {
public:
    virtual ~IScene() = default;

    // 获取场景名称（显示在左侧列表）
    virtual QString sceneName() const = 0;

    // 获取场景的具体 UI 控件（将嵌入到主窗口右侧）
    virtual QWidget* contentWidget() = 0;

    // 场景初始化
    virtual void initialize() {}

    // 场景清理（停止线程、释放资源）
    virtual void cleanup() {}
};

#endif // ISCENE_H
