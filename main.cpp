#include <QApplication>
#include "MainWindow.h"

/**
 * @brief 程序入口（替代 VC6 MFC 的 CWinApp::InitInstance）
 *
 * 迁移映射:
 *   CWinApp  theApp;          → QApplication app(argc, argv);
 *   InitInstance()            → main()
 *   m_pMainWnd->ShowWindow()  → mainWindow.show()
 *   CWinApp::Run()            → app.exec()
 */
int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("RadarControlSystem");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("RadarLab");

    // 全局样式（雷达暗色主题）
    app.setStyleSheet(R"(
        QMainWindow {
            background-color: #0a0a0a;
        }
        QMenuBar {
            background-color: #1a1a1a;
            color: #cccccc;
        }
        QMenuBar::item:selected {
            background-color: #333333;
        }
        QToolBar {
            background-color: #1a1a1a;
            border: none;
            spacing: 4px;
        }
        QStatusBar {
            background-color: #0a0a0a;
            color: #00ff00;
            font-family: monospace;
        }
        QGroupBox {
            color: #cccccc;
            border: 1px solid #333333;
            border-radius: 4px;
            margin-top: 8px;
            padding-top: 12px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 5px;
        }
    )");

    MainWindow mainWindow;
    mainWindow.show();

    return app.exec();
}
