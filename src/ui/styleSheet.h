#ifndef STYLESHEET_H
#define STYLESHEET_H

#include <QString>
#include <QColor>
#include <QDebug>
#include <QFile>

namespace StyleSheet
{

inline QString mainQss(const QColor& bColor)
{
    return "";
}

// 主控件（分组框）样式
inline QString groupBoxQss(const QColor& themeColor = QColor(24, 144, 255))
{
    return QString(R"(
            QGroupBox {
                font-size: 14px;
                font-weight: 500;
                color: #333333;
                border: 1px solid #E0E0E0;
                border-radius: 8px;
                margin-top: 10px;
                padding-top: 15px;
            }
            QGroupBox::title {
                subcontrol-origin: margin;
                left: 10px;
                padding: 0 8px;
            }
        )");
}

// SpinBox通用样式（支持传入主题色，区分不同宽度
inline QString spinBoxQss(int minWidth = 80, const QColor& themeColor = QColor(24, 144, 255))
{
    QString colorName = themeColor.name();
    QString lightBg = "#F0F7FF";
    QString upArrowPath = ":/images/upArrow.svg";
    QString downArrowPath = ":/images/downArrow.svg";

    return QString(R"(
        QSpinBox {
            min-width: %1px;
            max-width: %1px;
            height: 32px;
            font-size: 13px;
            color: #333333;
            background: #FFFFFF;
            border: 1px solid #DDDDDD;
            border-radius: 6px;
            padding: 0 24px 0 10px;
            selection-background-color: %2;
            selection-color: %3;
        }

        QSpinBox:hover {
            border-color: %3;
            background: #FAFAFA;
        }

        QSpinBox:focus {
            border: 2px solid %3;
            padding: 0 23px 0 9px;
            background: #FFFFFF;
        }

        QSpinBox::up-button, QSpinBox::down-button {
            subcontrol-origin: padding;
            subcontrol-position: right;
            width: 16px;
            height: 16px;
            border: none;
            background: transparent;
            padding: 0;
            margin: 0;
        }

        QSpinBox::up-button {
            subcontrol-position: top right;
            border-top-right-radius: 6px;
            image: url(%4);
        }

        QSpinBox::down-button {
            subcontrol-position: bottom right;
            border-bottom-right-radius: 6px;
            image: url(%5);
        }

        QSpinBox::up-button:hover, QSpinBox::down-button:hover {
            background: %2;
        }

        QSpinBox::up-button:pressed, QSpinBox::down-button:pressed {
            background: %3;
        }

        QSpinBox:disabled {
            background: #F5F5F5;
            color: #AAAAAA;
            border-color: #E0E0E0;
        }
        QSpinBox::up-button:disabled, QSpinBox::down-button:disabled {
            opacity: 0.5;
        }
    )")
        .arg(minWidth)          // %1
        .arg(lightBg)           // %2
        .arg(colorName)         // %3
        .arg(upArrowPath)       // %4
        .arg(downArrowPath);    // %5
       // .arg(minWidth - 1);     // %6 (备用，当前未使用，防止参数缺失报错)
}


// 滑块样式
inline QString sliderQss(const QColor& themeColor = QColor(24, 144, 255))
{
    return QString(R"(
            QSlider::groove:horizontal {
                height: 6px;
                background: #E0E0E0;
                border-radius: 3px;
            }
            QSlider::sub-page:horizontal {
                background: #2196F3;
                height: 6px;
                border-radius: 3px;
            }
            QSlider::handle:horizontal {
                width: 16px;
                height: 16px;
                background: %1;
                border-radius: 8px;
                margin: -5px 0;
            }
            QSlider::handle:horizontal:hover {
                background: %2;
            }
            QSlider::handle:horizontal:pressed {
                background: %3;
            }
        )").arg(themeColor.name())                      // 主色
        .arg(themeColor.lighter(110).name())        // hover浅色
        .arg(themeColor.darker(120).name());        // pressed深色

}

// 普通标签样式
inline QString labelQss()
{
    return R"(
            QLabel {
                font-size: 13px;
                color: #555555;
                padding-right: 8px;
            }
        )";
}

// 数值显示标签样式
inline QString valueLabelQss(const QColor& themeColor = QColor(24, 144, 255))
{
    return QString(R"(
            QLabel {
                font-size: 13px;
                color: %1;
                font-weight: 500;
                background-color: #F5F8FF;
                border-radius: 4px;
                padding: 4px 8px;
            }
        )").arg(themeColor.name());
}

// 下拉框样式
inline QString comboBoxQss(int minWidth = 180, const QColor& themeColor = QColor(24, 144, 255))
{
    return QString(R"(
        QComboBox {
            min-width: %1px;
            height: 32px;
            font-size: 13px;
            color: #2d3748;
            background: #ffffff;
            border: 1px solid #d8dee6;
            border-radius: 6px;
            padding: 0 30px 0 10px;
        }
        QComboBox:hover {
            border-color: %2;
            background: #fbfdff;
        }
        QComboBox:focus {
            border: 2px solid %2;
            padding: 0 29px 0 9px;
        }
        QComboBox::drop-down {
            width: 24px;
            border: none;
            subcontrol-origin: padding;
            subcontrol-position: top right;
        }
        QComboBox::down-arrow {
            width: 12px;
            height: 12px;
            image: url(:/images/downArrow.svg);
        }
        QComboBox:disabled {
            color: #9aa0a6;
            background: #f3f4f6;
            border-color: #e5e7eb;
        }

        QComboBox QAbstractItemView {
            border: none;
            outline: 0;
            background: transparent;
            selection-background-color: #eaf4ff;
            selection-color: #1f2937;
        }

        QComboBox QListView {
            border: 1px solid #d8dee6;
            border-radius: 8px;
            padding: 4px;
            background: #ffffff;
        }
        QComboBox QListView::item {
            min-height: 28px;
            padding: 4px 10px;
            border-radius: 5px;
            margin: 1px 0;
        }
        QComboBox QListView::item:hover {
            background: #f4f9ff;
        }
        QComboBox QListView::item:selected {
            background: #eaf4ff;
            color: #1f2937;
        }
    )").arg(minWidth).arg(themeColor.name());
}

// 进度条显示样式
inline QString progressBarQss(const QColor& chunkColor = QColor(46, 204, 113),
                              const QColor& borderColor = QColor(221, 221, 221),
                              int borderRadius = 4,
                              int height = 20)
{
    return QString(R"(
        QProgressBar {
            border: 1px solid %2;
            border-radius: %3px;
            background: white;
            text-align: center;
            height: %4px;
        }
        QProgressBar::chunk {
            background: %1;
            border-radius: %3px;
        }
    )").arg(chunkColor.name(), borderColor.name()).arg(borderRadius).arg(height);
}

// 线程状态表格样式
inline QString threadStatusTableQss()
{
    return R"(
        QTableWidget {
            border: 1px solid #dfe5ec;
            border-radius: 10px;
            background: #ffffff;
            alternate-background-color: #fafcff;
            color: #2f3a4a;
        }
        QTableWidget::item {
            border: none;
            padding: 0 8px;
        }
        QTableWidget::item:hover {
            background: #f2f8ff;
        }
        QHeaderView::section {
            background: #f5f8fc;
            color: #5a6678;
            border: none;
            border-bottom: 1px solid #e9eef5;
            padding: 8px 10px;
            font-weight: 600;
        }
        QScrollBar:vertical {
            width: 8px;
            background: transparent;
            margin: 6px 2px 6px 0;
        }
        QScrollBar::handle:vertical {
            background: #d4dbe6;
            min-height: 24px;
            border-radius: 4px;
        }
        QScrollBar::handle:vertical:hover {
            background: #bcc6d4;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0px;
        }
        QPushButton {
            border: 1px solid #c7d2e0;
            border-radius: 12px;
            background: #ffffff;
            color: #3d4b61;
            padding: 2px 10px;
            min-width: 56px;
        }
        QPushButton:hover {
            background: #f3f8ff;
            border-color: #96b6e2;
        }
        QPushButton:disabled {
            color: #a6afbc;
            border-color: #e2e7ee;
            background: #f7f9fc;
        }
    )";
}


// 开始计算按钮样式
inline static QString startCalcBtnQss() {
    return R"(
            QPushButton {
                background: #2ecc71;
                color: white;
                padding: 10px 25px;
                border: none;
                border-radius: 4px;
                font-weight: bold;
                font-size: 13px;
            }
            QPushButton:hover {
                background: #27ae60;
            }
        )";
}

// 状态1：停止计算按钮样式（红色+停止图标）
inline static QString stopCalcBtnQss() {
    return R"(
            QPushButton {
                background: #e74c3c;
                color: white;
                padding: 10px 25px;
                border: none;
                border-radius: 4px;
                font-weight: bold;
                font-size: 13px;
            }
            QPushButton:hover {
                background: #c0392b;
            }
        )";
}

// 状态2：继续计算按钮样式（蓝色+继续图标）
inline static QString resumeCalcBtnQss() {
    return R"(
            QPushButton {
                background: #3498db;
                color: white;
                padding: 10px 25px;
                border: none;
                border-radius: 4px;
                font-weight: bold;
                font-size: 13px;
            }
            QPushButton:hover {
                background: #2980b9;
            }
        )";
}




}
#endif // STYLESHEET_H
