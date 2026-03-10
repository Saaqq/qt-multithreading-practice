#include "mainwindow.h"
#include "core/scenemanager.h"
#include "scenes/matrixscene.h"
#include "scenes/producerconsumerscene.h"
#include <QHBoxLayout>
#include <QListWidget>
#include <QStackedWidget>
#include <QLabel>
#include <QSplitter>
#include <QCloseEvent>
#include <QSignalBlocker>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Qt 多线程实战演练平台");
    resize(1200, 800);

    // 1. 创建核心容器
    QWidget* centralWidget = new QWidget(this);
    QHBoxLayout* mainLayout = new QHBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 2. 左侧导航栏 (固定宽度)
    m_listWidget = new QListWidget();
    m_listWidget->setFixedWidth(200);
    m_listWidget->setStyleSheet(R"(
        QListWidget {
            border-right: 1px solid #ddd;
            background: #f5f5f5;
            font-size: 14px;
        }
        QListWidget::item {
            height: 50px;
            padding-left: 20px;
            border-bottom: 1px solid #eee;
        }
        QListWidget::item:selected {
            background: #3498db;
            color: white;
        }
        QListWidget::item:hover {
            background: #e0e0e0;
        }
    )");

    // 3. 右侧内容区 (堆叠窗口)
    m_stackWidget = new QStackedWidget();
    m_stackWidget->setStyleSheet("background: white;");

    // 4. 组装
    mainLayout->addWidget(m_listWidget);
    mainLayout->addWidget(m_stackWidget);
    setCentralWidget(centralWidget);

    // 5. 初始化场景

    // 6. 绑定逻辑
    SceneManager::instance()->setStackWidget(m_stackWidget);

    connect(m_listWidget, &QListWidget::currentRowChanged, this, [this](int row){
        auto *item = m_listWidget->item(row);
        if (!item) {
            return;
        }

        const int sceneIndex = item->data(Qt::UserRole).toInt();
        if (sceneIndex < 0) {
            QMessageBox::information(this, "Coming soon", "This scene is not implemented yet.");
            if (m_lastValidRow >= 0) {
                QSignalBlocker blocker(m_listWidget);
                m_listWidget->setCurrentRow(m_lastValidRow);
            }
            return;
        }

        SceneManager::instance()->switchScene(sceneIndex);
        m_lastValidRow = row;
    });

    registerBuiltInScenes(m_listWidget);
    if (m_listWidget->count() > 0) {
        m_lastValidRow = 0;
        m_listWidget->setCurrentRow(0);
    }
}

MainWindow::~MainWindow() {}

void MainWindow::registerBuiltInScenes(QListWidget* listWidget) {
    int sceneIndex = 0;

    IScene* matrixScene = new MatrixScene(this);
    SceneManager::instance()->registerScene(matrixScene);
    {
        auto *item = new QListWidgetItem(matrixScene->sceneName());
        item->setData(Qt::UserRole, sceneIndex++);
        listWidget->addItem(item);
    }

    IScene* producerConsumerScene = new ProducerConsumerScene(this);
    SceneManager::instance()->registerScene(producerConsumerScene);
    {
        auto *item = new QListWidgetItem(producerConsumerScene->sceneName());
        item->setData(Qt::UserRole, sceneIndex++);
        listWidget->addItem(item);
    }

    // 预留未来扩展
    auto addPlaceholder = [listWidget](const QString &text) {
        auto *item = new QListWidgetItem(text);
        item->setData(Qt::UserRole, -1);
        item->setForeground(QBrush(QColor("#8c95a3")));
        item->setToolTip("Coming soon");
        listWidget->addItem(item);
    };
    addPlaceholder("DAG 任务调度 (开发中)");
}

void MainWindow::closeEvent(QCloseEvent *event) {
    // 程序退出前清理所有场景资源（停止线程）
    IScene* current = SceneManager::instance()->currentScene();
    if (current) {
        current->cleanup();
    }

    // 清理所有已注册场景
    for (int i = 0; i < m_listWidget->count(); ++i) {
        // 实际项目中应维护场景列表进行清理
    }

    QMainWindow::closeEvent(event);
}
