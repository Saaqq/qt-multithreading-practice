#ifndef SCENEMANAGER_H
#define SCENEMANAGER_H

#include <QObject>
#include <QVector>
#include <QStackedWidget>
#include "iscene.h"

/**
 * @brief 场景管理器 - 单例模式
 * 负责注册场景、管理右侧 QStackedWidget 的切换
 */
class SceneManager : public QObject
{
    Q_OBJECT
public:
    static SceneManager* instance();

    // 注册一个新场景
    void registerScene(IScene* scene);

    // 切换场景
    void switchScene(int index);

    // 获取当前场景
    IScene* currentScene() const;

    // 设置右侧显示区域
    void setStackWidget(QStackedWidget* widget);

signals:
    void sceneChanged(int index);

private:
    explicit SceneManager(QObject *parent = nullptr);
    QVector<IScene*> m_scenes;
    QStackedWidget* m_stackWidget;
    int m_activeIndex = -1;
};

#endif // SCENEMANAGER_H
