#include "scenemanager.h"

SceneManager::SceneManager(QObject *parent)
    : QObject(parent), m_stackWidget(nullptr) {}

SceneManager* SceneManager::instance() {
    static SceneManager instance;
    return &instance;
}

void SceneManager::registerScene(IScene* scene) {
    if (!scene) return;

    m_scenes.append(scene);
    if (m_stackWidget) {
        m_stackWidget->addWidget(scene->contentWidget());
    }
}

void SceneManager::switchScene(int index) {
    if (index < 0 || index >= m_scenes.size()) return;
    if (!m_stackWidget) return;

    if (m_activeIndex == index) {
        return;
    }

    // 清理旧场景资源
    if (m_activeIndex >= 0 && m_activeIndex < m_scenes.size()) {
        IScene* oldScene = m_scenes[m_activeIndex];
        if (oldScene) {
            oldScene->cleanup();
        }
    }

    m_stackWidget->setCurrentIndex(index);
    if (m_scenes[index]) {
        m_scenes[index]->initialize();
    }
    m_activeIndex = index;
    emit sceneChanged(index);
}

IScene* SceneManager::currentScene() const {
    if (m_activeIndex >= 0 && m_activeIndex < m_scenes.size()) {
        return m_scenes[m_activeIndex];
    }
    // Fallback: if no scene has been activated yet.
    if (m_stackWidget && m_stackWidget->currentIndex() >= 0 && m_stackWidget->currentIndex() < m_scenes.size()) {
        return m_scenes[m_stackWidget->currentIndex()];
    }
    return nullptr;
}

void SceneManager::setStackWidget(QStackedWidget* widget) {
    m_stackWidget = widget;
    // 将已注册的场景添加到堆叠窗口
    for (IScene* scene : m_scenes) {
        m_stackWidget->addWidget(scene->contentWidget());
    }
}
